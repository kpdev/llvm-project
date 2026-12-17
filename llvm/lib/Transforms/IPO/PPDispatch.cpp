//===- PPDispatch.cpp - Optimize PP multimethod calls
//-----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "llvm/Transforms/IPO/PPDispatch.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/Analysis/AliasAnalysis.h"
#include "llvm/Analysis/AssumptionCache.h"
#include "llvm/Analysis/BlockFrequencyInfo.h"
#include "llvm/Analysis/InlineCost.h"
#include "llvm/Analysis/Loads.h"
#include "llvm/Analysis/OptimizationRemarkEmitter.h"
#include "llvm/Analysis/ProfileSummaryInfo.h"
#include "llvm/Analysis/TargetLibraryInfo.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Metadata.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PPMetadata.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/TargetParser/Triple.h"
#include "llvm/Transforms/Utils/CallPromotionUtils.h"
#include "llvm/Transforms/Utils/Cloning.h"
#include "llvm/Transforms/Utils/Local.h"
#include <algorithm>
#include <optional>

using namespace llvm;
using namespace llvm::PatternMatch;

#define DEBUG_TYPE "pp-dispatch"

static void emitMissed(FunctionAnalysisManager &FAM, Instruction &I,
                       StringRef Name, StringRef Reason) {
  auto &ORE =
      FAM.getResult<OptimizationRemarkEmitterAnalysis>(*I.getFunction());
  ORE.emit([&]() {
    return OptimizationRemarkMissed(DEBUG_TYPE, Name, &I)
           << ore::NV("Reason", Reason);
  });
}

static void emitCostMissed(FunctionAnalysisManager &FAM, CallBase &CB,
                           StringRef Name, const InlineCost &Cost) {
  auto &ORE =
      FAM.getResult<OptimizationRemarkEmitterAnalysis>(*CB.getFunction());
  ORE.emit([&]() {
    auto R = OptimizationRemarkMissed(DEBUG_TYPE, Name, &CB);
    if (Cost.isNever())
      R << ore::NV("Reason", Cost.getReason());
    else
      R << "inline cost " << ore::NV("Cost", Cost.getCost())
        << " exceeds threshold " << ore::NV("Threshold", Cost.getThreshold());
    return R;
  });
}

static InlineCost getPPInlineCost(CallBase &CB, Function &Callee,
                                  const InlineParams &Params,
                                  FunctionAnalysisManager &FAM,
                                  ProfileSummaryInfo &PSI) {
  return getInlineCost(
      CB, &Callee, Params, FAM.getResult<TargetIRAnalysis>(Callee),
      [&](Function &F) -> AssumptionCache & {
        return FAM.getResult<AssumptionAnalysis>(F);
      },
      [&](Function &F) -> const TargetLibraryInfo & {
        return FAM.getResult<TargetLibraryAnalysis>(F);
      },
      [&](Function &F) -> BlockFrequencyInfo & {
        return FAM.getResult<BlockFrequencyAnalysis>(F);
      },
      &PSI);
}

static cl::opt<bool> PPGuardedDispatch(
    "pp-guarded-dispatch", cl::Hidden, cl::init(true),
    cl::desc("Promote PP table calls using concrete argument types"));

static cl::opt<bool> PPForwardTags(
    "pp-forward-tags", cl::Hidden, cl::init(true),
    cl::desc("Forward proven stored values to PP dispatch tag loads"));

static cl::opt<bool> PPDirectDispatch(
    "pp-direct-dispatch", cl::Hidden, cl::init(true),
    cl::desc("Resolve PP table calls with proven tags and registrations"));

// The frontend may address a tag through a zero-offset head GEP. Match the
// dispatcher's direct tag address without imposing this IR shape on CodeGen.
static bool canonicalizeTagAddresses(Function &F) {
  bool Changed = false;
  for (Instruction &I : instructions(F)) {
    Value *Ptr = nullptr;
    if (auto *SI = dyn_cast<StoreInst>(&I))
      Ptr = SI->getPointerOperand();
    else if (auto *LI = dyn_cast<LoadInst>(&I))
      if (LI->getMetadata(PPDispatchTagMD))
        Ptr = LI->getPointerOperand();
    auto *GEP = dyn_cast_or_null<GetElementPtrInst>(Ptr);
    if (!GEP)
      continue;
    Value *Base = GEP->getPointerOperand();
    Value *Stripped = Base->stripPointerCasts();
    if (Base != Stripped && Base->getType() == Stripped->getType()) {
      GEP->setOperand(GEP->getPointerOperandIndex(), Stripped);
      Changed = true;
    }
  }
  return Changed;
}

// Only forward stores, not load CSE: replacing another load would also require
// merging its alias metadata. The configured AA pipeline must prove writes
// between the store and load harmless.
static void forwardTagLoads(Function &F, FunctionAnalysisManager &FAM) {
  SmallVector<LoadInst *, 8> Loads;
  for (Instruction &I : instructions(F))
    if (auto *LI = dyn_cast<LoadInst>(&I))
      if (LI->isSimple() && LI->getMetadata(PPDispatchTagMD))
        Loads.push_back(LI);
  if (Loads.empty())
    return;

  // Address canonicalization and load replacement do not change the CFG.
  auto PA = PreservedAnalyses::none();
  PA.preserveSet<CFGAnalyses>();
  if (canonicalizeTagAddresses(F))
    FAM.invalidate(F, PA);
  for (LoadInst *LI : Loads) {
    // Reacquire AA after a replacement invalidates its dependent analyses.
    auto &AA = FAM.getResult<AAManager>(F);
    BatchAAResults BatchAA(AA);
    BasicBlock *BB = LI->getParent();
    auto Scan = LI->getIterator();
    SmallPtrSet<BasicBlock *, 8> Visited;
    unsigned Budget = 256;
    StringRef Reason = "no available stored tag";
    bool Forwarded = false;
    while (Budget && Visited.insert(BB).second) {
      bool IsLoadCSE = false;
      unsigned Scanned = 0;
      Value *Available = FindAvailableLoadedValue(
          LI, BB, Scan, Budget, &BatchAA, &IsLoadCSE, &Scanned);
      Budget -= std::min(Budget, Scanned);
      if (Available) {
        if (IsLoadCSE) {
          Reason = "load reuse requires alias metadata merging";
        } else if (Available->getType() != LI->getType()) {
          Reason = "stored tag has a different IR type";
        } else {
          auto &ORE = FAM.getResult<OptimizationRemarkEmitterAnalysis>(F);
          ORE.emit([&]() {
            return OptimizationRemark(DEBUG_TYPE, "TagForwarded", LI)
                   << "forwarded a stored value to a PP tag load";
          });
          LI->replaceAllUsesWith(Available);
          LI->eraseFromParent();
          FAM.invalidate(F, PA);
          Forwarded = true;
        }
        break;
      }
      if (!Budget) {
        Reason = "tag search instruction limit reached";
        break;
      }
      if (Scan != BB->begin()) {
        Reason = "intervening write may clobber the tag";
        break;
      }
      // No PHI construction: only continue along an unambiguous predecessor.
      BasicBlock *Pred = BB->getSinglePredecessor();
      if (!Pred) {
        if (!pred_empty(BB))
          Reason = "tag search stopped at a control-flow merge";
        break;
      }
      BB = Pred;
      Scan = BB->end();
      if (Visited.contains(BB))
        Reason = "tag search stopped at a cycle";
    }
    if (!Forwarded)
      emitMissed(FAM, *LI, "TagNotForwarded", Reason);
  }
}

struct PPTableAccess {
  LoadInst *Load;
  Value *Index;
  StringRef ImplSection;
  unsigned Arity;
};

static std::optional<PPTableAccess> getPPTableAccess(CallBase &CB) {
  auto *Load = dyn_cast<LoadInst>(CB.getCalledOperand());
  if (!Load || !Load->isSimple())
    return std::nullopt;
  auto *MD = Load->getMetadata(PPDispatchTableMD);
  if (!MD || MD->getNumOperands() != 2)
    return std::nullopt;
  auto *Section = dyn_cast_or_null<MDString>(MD->getOperand(0));
  auto *Arity = mdconst::dyn_extract<ConstantInt>(MD->getOperand(1));
  if (!Section || !Arity || !Arity->getType()->isIntegerTy(32) ||
      Arity->isZero() || Arity->getZExtValue() > CB.arg_size())
    return std::nullopt;
  StringRef Fn = Section->getString();
  if (!Fn.consume_front("pp_impl_") || Fn.empty())
    return std::nullopt;
  auto *GEP = dyn_cast<GetElementPtrInst>(Load->getPointerOperand());
  if (!GEP || GEP->getNumIndices() != 1 ||
      GEP->getSourceElementType() != Load->getType())
    return std::nullopt;
  auto *Table = dyn_cast<GlobalVariable>(GEP->getPointerOperand());
  if (!Table || !Table->isConstant() || !Table->isDeclaration() ||
      !Table->hasExternalLinkage() || !Table->hasHiddenVisibility())
    return std::nullopt;
  StringRef TableName = Table->getName();
  if (!TableName.consume_front("__start_pp_table_") || TableName != Fn)
    return std::nullopt;
  return PPTableAccess{Load, GEP->getOperand(1), Section->getString(),
                       static_cast<unsigned>(Arity->getZExtValue())};
}

// Keep the symbolic identity, not the address or a proposed numeric index.
// The empty name denotes the separate, ABI-defined zero specialization.
static bool getPPTag(Value *V, StringRef &Tag) {
  Value *Narrow;
  if (match(V, m_ZExt(m_Value(Narrow))))
    V = Narrow;
  if (match(V, m_ZeroInt())) {
    Tag = {};
    return true;
  }
  auto *Op = dyn_cast<Operator>(V);
  if (!Op || Op->getOpcode() != Instruction::PtrToInt ||
      !Op->getType()->isIntegerTy(32))
    return false;
  auto *Sym = dyn_cast<GlobalVariable>(Op->getOperand(0));
  if (!Sym || !Sym->isDeclaration() || !Sym->hasExternalLinkage() ||
      !Sym->hasHiddenVisibility())
    return false;
  Tag = Sym->getName();
  return Tag.consume_front("__pp_tagval_") && !Tag.empty();
}

static bool getPPTuple(const PPTableAccess &Access,
                       SmallVectorImpl<StringRef> &Tags) {
  Tags.resize(Access.Arity);
  Value *Index = Access.Index;
  // Follow the row-major recurrence emitted by CodeGen. The first
  // 0 * count + tag has been folded by InlineFunction.
  for (unsigned Axis = Access.Arity; Axis-- != 0;) {
    Value *Tag = Index;
    if (Axis) {
      Value *Scaled;
      if (!match(Index, m_Add(m_Value(Scaled), m_Value(Tag))) ||
          !match(Scaled, m_Mul(m_Value(Index), m_Value())))
        return false;
    }
    if (!getPPTag(Tag, Tags[Axis]))
      return false;
  }
  return true;
}

static bool matchesPPMarker(const Value *V, StringRef Tag) {
  auto *Marker = dyn_cast<GlobalVariable>(V);
  if (!Marker || !Marker->hasSection() ||
      !Marker->getSection().starts_with("pp_specs_"))
    return false;
  StringRef Name = Marker->getName();
  if (!Name.consume_front("__pp_marker_"))
    return false;
  if (!Tag.empty())
    return Name == Tag;
  if (!Marker->hasInitializer())
    return false;
  const Constant *LabelAddress =
      Marker->getInitializer()->getAggregateElement(0u);
  StringRef Label;
  return LabelAddress && getConstantStringInfo(LabelAddress, Label) &&
         Label == "void";
}

// Index the very same retained records that LLD uses. The frontend's handler
// hint is deliberately not consulted, even when it names a valid handler.
class PPImplRecords {
  const Module &M;
  std::optional<StringMap<SmallVector<const ConstantArray *, 1>>> Sections;

public:
  explicit PPImplRecords(const Module &M) : M(M) {}

  Function *find(StringRef Section, ArrayRef<StringRef> Tags) {
    if (!Sections) {
      Sections.emplace();
      SmallVector<GlobalValue *, 16> Used;
      collectUsedGlobalVariables(M, Used, /*CompilerUsed=*/false);
      for (const GlobalValue *GV : Used) {
        auto *Record = dyn_cast<GlobalVariable>(GV);
        if (!Record || !Record->hasLocalLinkage() ||
            !Record->hasInitializer() ||
            !Record->getSection().starts_with("pp_impl_"))
          continue;
        if (auto *Init = dyn_cast<ConstantArray>(Record->getInitializer()))
          (*Sections)[Record->getSection()].push_back(Init);
      }
    }
    auto It = Sections->find(Section);
    if (It == Sections->end())
      return nullptr;
    Function *Target = nullptr;
    for (const ConstantArray *Record : It->second) {
      if (Record->getNumOperands() != Tags.size() + 1)
        continue;
      bool Matches = true;
      for (auto [Axis, Tag] : enumerate(Tags))
        if (!matchesPPMarker(Record->getOperand(Axis + 1), Tag)) {
          Matches = false;
          break;
        }
      if (!Matches)
        continue;
      auto *Handler = dyn_cast<Function>(Record->getOperand(0));
      if (Target || !Handler)
        return nullptr;
      Target = Handler;
    }
    return Target;
  }
};

static bool tryDirectDispatch(CallBase &CB, PPImplRecords &Records,
                              FunctionAnalysisManager &FAM) {
  auto Access = getPPTableAccess(CB);
  SmallVector<StringRef, 4> Tags;
  if (!Access || !getPPTuple(*Access, Tags))
    return false;

  Function *Handler = Records.find(Access->ImplSection, Tags);
  if (!Handler || Handler->isDeclarationForLinker() || !Handler->isDSOLocal() ||
      Handler->isInterposable() || Handler->isVarArg() ||
      Handler->getFunctionType() != CB.getFunctionType() ||
      Handler->getCallingConv() != CB.getCallingConv() ||
      !isLegalToPromote(CB, Handler))
    return false;

  promoteCall(CB, Handler);
  RecursivelyDeleteTriviallyDeadInstructions(Access->Load);
  Function &Caller = *CB.getFunction();
  // Replacing a call can invalidate memory and call-site analyses, not the CFG.
  auto PA = PreservedAnalyses::none();
  PA.preserveSet<CFGAnalyses>();
  FAM.invalidate(Caller, PA);
  auto &ORE = FAM.getResult<OptimizationRemarkEmitterAnalysis>(Caller);
  ORE.emit([&]() {
    return OptimizationRemark(DEBUG_TYPE, "DirectDispatch", &CB)
           << "direct PP call to proven handler " << ore::NV("Callee", Handler);
  });
  return true;
}

static void promoteGuarded(CallBase &CB, Function &Candidate,
                           const InlineParams &Params,
                           FunctionAnalysisManager &FAM,
                           ProfileSummaryInfo &PSI) {
  // Check again on the cloned call with the real arguments and attributes.
  InlineCost Cost = getPPInlineCost(CB, Candidate, Params, FAM, PSI);
  if (!Cost) {
    emitCostMissed(FAM, CB, "NotPromoted", Cost);
    return;
  }
  // No profile evidence exists for this candidate; do not invent weights.
  promoteCallWithIfThenElse(CB, &Candidate);
  Function &Caller = *CB.getFunction();
  FAM.invalidate(Caller, PreservedAnalyses::none());
  auto &ORE = FAM.getResult<OptimizationRemarkEmitterAnalysis>(Caller);
  ORE.emit([&]() {
    return OptimizationRemark(DEBUG_TYPE, "GuardedPromotion", &CB)
           << "guarded PP call to inlineable handler "
           << ore::NV("Callee", &Candidate);
  });
}

PreservedAnalyses PPDispatchPass::run(Module &M, ModuleAnalysisManager &AM) {
  SmallPtrSet<Function *, 8> ForwardTagsIn;
  SmallVector<std::pair<CallBase *, Function *>, 8> Calls;
  bool Changed = false;
  for (Function &F : M) {
    for (Instruction &I : instructions(F)) {
      auto *CB = dyn_cast<CallBase>(&I);
      if (!CB)
        continue;
      MDNode *MD = CB->getMetadata(PPCallCandidateMD);
      if (!MD)
        continue;
      // This is a consumed frontend hint, not a proof of the runtime target.
      CB->setMetadata(PPCallCandidateMD, nullptr);
      Changed = true;
      auto *Name = MD->getNumOperands() == 1
                       ? dyn_cast<MDString>(MD->getOperand(0))
                       : nullptr;
      if (!Name)
        continue;
      Function *Candidate = M.getFunction(Name->getString());
      if (PPForwardTags || PPGuardedDispatch)
        Calls.emplace_back(CB, Candidate);
    }
  }

  if (Calls.empty())
    return Changed ? PreservedAnalyses::none() : PreservedAnalyses::all();

  auto &FAM = AM.getResult<FunctionAnalysisManagerModuleProxy>(M).getManager();
  auto &PSI = AM.getResult<ProfileSummaryAnalysis>(M);
  auto GetAssumptionCache = [&FAM](Function &F) -> AssumptionCache & {
    return FAM.getResult<AssumptionAnalysis>(F);
  };
  SmallVector<std::pair<CallBase *, Function *>, 8> Deferred;
  const bool TryDirect = PPDirectDispatch && PPForwardTags &&
                         M.getTargetTriple().isOSBinFormatELF() &&
                         M.getPICLevel() == PICLevel::NotPIC;
  const InlineParams PromotionParams =
      getInlineParams(InlineConstants::IndirectCallThreshold);
  for (auto [CB, Candidate] : Calls) {
    Function *Dispatcher = CB->getCalledFunction();
    Function *Caller = CB->getFunction();
    if (!Dispatcher || Dispatcher->isDeclaration()) {
      emitMissed(FAM, *CB, "DispatcherNotInlined",
                 "dispatcher definition is unavailable");
      continue;
    }
    if (Caller->hasOptNone() ||
        Dispatcher->hasFnAttribute(Attribute::NoInline) || CB->isNoInline() ||
        CB->isMustTailCall()) {
      emitMissed(FAM, *CB, "DispatcherNotInlined",
                 "optnone, noinline or musttail boundary");
      continue;
    }

    CallBase *TableCall = nullptr;
    for (Instruction &I : instructions(Dispatcher)) {
      auto *Call = dyn_cast<CallBase>(&I);
      if (Call && Call->isIndirectCall()) {
        if (TableCall) {
          TableCall = nullptr;
          break;
        }
        TableCall = Call;
      }
    }
    if (!TableCall) {
      emitMissed(FAM, *CB, "DispatcherNotInlined",
                 "dispatcher must have exactly one indirect call");
      continue;
    }
    const bool CanDirect = TryDirect && !Dispatcher->isDeclarationForLinker() &&
                           Dispatcher->isDSOLocal() &&
                           !Dispatcher->isInterposable() &&
                           getPPTableAccess(*TableCall).has_value();

    // No target-frequency evidence exists for a frontend candidate. Only add
    // a speculative edge if it exposes an inlineable handler, and never grow
    // size-optimized callers with an unprofiled guard. Cost the cloned call
    // again below, where actual arguments and merged attributes are available.
    bool Promote = false;
    if (PPGuardedDispatch) {
      if (!Candidate || Candidate->isDeclaration()) {
        emitMissed(FAM, *CB, "NotPromoted",
                   "handler definition is unavailable");
      } else if (Candidate == Caller) {
        emitMissed(FAM, *CB, "NotPromoted", "recursive handler candidate");
      } else if (Caller->hasOptSize()) {
        emitMissed(FAM, *CB, "NotPromoted",
                   "unprofiled guard in a size-optimized caller");
      } else if (TableCall->getMetadata(LLVMContext::MD_prof)) {
        emitMissed(FAM, *CB, "NotPromoted",
                   "leave profiled targets to LLVM ICP");
      } else if (TableCall->getCallingConv() != Candidate->getCallingConv() ||
                 !isLegalToPromote(*TableCall, Candidate)) {
        emitMissed(FAM, *CB, "NotPromoted", "incompatible handler signature");
      } else {
        InlineCost Cost =
            getPPInlineCost(*TableCall, *Candidate, PromotionParams, FAM, PSI);
        Promote = bool(Cost);
        if (!Promote)
          emitCostMissed(FAM, *CB, "NotPromoted", Cost);
      }
    }
    if (!PPForwardTags && !Promote)
      continue;

    InlineCost Cost =
        getPPInlineCost(*CB, *Dispatcher, getInlineParams(), FAM, PSI);
    if (!Cost) {
      emitCostMissed(FAM, *CB, "DispatcherNotInlined", Cost);
      continue;
    }

    BlockFrequencyInfo *CallerBFI = nullptr;
    if (Dispatcher->getEntryCount()) {
      CallerBFI = &FAM.getResult<BlockFrequencyAnalysis>(*Caller);
      // Without a call count, InlineFunction scales cloned counts to zero.
      // Preserve the original boundary rather than invent a profile.
      if (!PSI.getProfileCount(*CB, CallerBFI)) {
        emitMissed(FAM, *CB, "DispatcherNotInlined",
                   "profiled dispatcher has no known caller count");
        continue;
      }
    }
    DebugLoc CallLoc = CB->getDebugLoc();
    BasicBlock *CallBlock = CB->getParent();
    InlineFunctionInfo IFI(GetAssumptionCache, &PSI, CallerBFI);
    InlineResult Result = InlineFunction(*CB, IFI);
    if (!Result.isSuccess()) {
      emitMissed(FAM, *CB, "DispatcherNotInlined", Result.getFailureReason());
      continue;
    }
    FAM.invalidate(*Caller, PreservedAnalyses::none());
    FAM.invalidate(*Dispatcher, PreservedAnalyses::none());
    auto &ORE = FAM.getResult<OptimizationRemarkEmitterAnalysis>(*Caller);
    ORE.emit([&]() {
      return OptimizationRemark(DEBUG_TYPE, "DispatcherInlined", CallLoc,
                                CallBlock)
             << "inlined PP dispatcher " << ore::NV("Callee", Dispatcher);
    });
    if (PPForwardTags)
      ForwardTagsIn.insert(Caller);
    if (!Promote && !CanDirect)
      continue;
    for (CallBase *Call : IFI.InlinedCallSites) {
      if (!Call->isIndirectCall())
        continue;
      if (!Call->getDebugLoc())
        Call->setDebugLoc(CallLoc);
      if (CanDirect)
        Deferred.emplace_back(Call, Promote ? Candidate : nullptr);
      else
        promoteGuarded(*Call, *Candidate, PromotionParams, FAM, PSI);
      break;
    }
  }
  for (Function *F : ForwardTagsIn)
    forwardTagLoads(*F, FAM);
  PPImplRecords Records(M);
  for (auto [Call, Candidate] : Deferred)
    if (!tryDirectDispatch(*Call, Records, FAM) && Candidate)
      promoteGuarded(*Call, *Candidate, PromotionParams, FAM, PSI);
  return Changed ? PreservedAnalyses::none() : PreservedAnalyses::all();
}
