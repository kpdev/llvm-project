//===- PPDispatch.cpp - Optimize PP multimethod calls -----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "llvm/Transforms/IPO/PPDispatch.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Analysis/AliasAnalysis.h"
#include "llvm/Analysis/AssumptionCache.h"
#include "llvm/Analysis/BlockFrequencyInfo.h"
#include "llvm/Analysis/Loads.h"
#include "llvm/Analysis/ProfileSummaryInfo.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Metadata.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PPMetadata.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Transforms/Utils/CallPromotionUtils.h"
#include "llvm/Transforms/Utils/Cloning.h"
#include <algorithm>

using namespace llvm;

static cl::opt<bool> PPGuardedDispatch(
    "pp-guarded-dispatch", cl::Hidden, cl::init(true),
    cl::desc("Promote PP table calls using concrete argument types"));

static cl::opt<bool> PPForwardTags(
    "pp-forward-tags", cl::Hidden, cl::init(true),
    cl::desc("Forward proven stored values to PP dispatch tag loads"));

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
    while (Budget && Visited.insert(BB).second) {
      bool IsLoadCSE = false;
      unsigned Scanned = 0;
      Value *Available = FindAvailableLoadedValue(
          LI, BB, Scan, Budget, &BatchAA, &IsLoadCSE, &Scanned);
      Budget -= std::min(Budget, Scanned);
      if (Available) {
        if (!IsLoadCSE && Available->getType() == LI->getType()) {
          LI->replaceAllUsesWith(Available);
          LI->eraseFromParent();
          FAM.invalidate(F, PA);
        }
        break;
      }
      // No PHI construction: only continue along an unambiguous predecessor.
      if (Scan != BB->begin() || !(BB = BB->getSinglePredecessor()))
        break;
      Scan = BB->end();
    }
  }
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
      if ((PPForwardTags || (PPGuardedDispatch && Candidate &&
                             !Candidate->isDeclaration())) &&
          !F.hasOptNone())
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
  for (auto [CB, Candidate] : Calls) {
    Function *Dispatcher = CB->getCalledFunction();
    if (!Dispatcher || Dispatcher->isDeclaration() ||
        Dispatcher->hasFnAttribute(Attribute::NoInline) || CB->isNoInline() ||
        CB->isMustTailCall())
      continue;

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
    // The speculative policy has no profile split model. Leave profiled
    // indirect calls for LLVM's profile-driven promotion instead.
    bool Promote = PPGuardedDispatch && Candidate &&
                   !Candidate->isDeclaration() && TableCall &&
                   TableCall->getCallingConv() == Candidate->getCallingConv() &&
                   !TableCall->getMetadata(LLVMContext::MD_prof) &&
                   isLegalToPromote(*TableCall, Candidate);
    if (!TableCall)
      continue;

    DebugLoc CallLoc = CB->getDebugLoc();
    Function *Caller = CB->getFunction();
    BlockFrequencyInfo *CallerBFI = nullptr;
    if (Dispatcher->getEntryCount()) {
      CallerBFI = &FAM.getResult<BlockFrequencyAnalysis>(*Caller);
      // Without a call count, InlineFunction scales cloned counts to zero.
      // Preserve the original boundary rather than invent a profile.
      if (!PSI.getProfileCount(*CB, CallerBFI))
        continue;
    }
    InlineFunctionInfo IFI(GetAssumptionCache, &PSI, CallerBFI);
    if (!InlineFunction(*CB, IFI).isSuccess())
      continue;
    FAM.invalidate(*Caller, PreservedAnalyses::none());
    FAM.invalidate(*Dispatcher, PreservedAnalyses::none());
    if (PPForwardTags)
      ForwardTagsIn.insert(Caller);
    if (!Promote)
      continue;
    for (CallBase *Call : IFI.InlinedCallSites) {
      if (Call->isIndirectCall()) {
        if (!Call->getDebugLoc())
          Call->setDebugLoc(CallLoc);
        // The table remains the source of truth. No profile evidence exists
        // for this candidate, so do not invent branch weights.
        promoteCallWithIfThenElse(*Call, Candidate);
        break;
      }
    }
  }
  for (Function *F : ForwardTagsIn)
    forwardTagLoads(*F, FAM);
  return Changed ? PreservedAnalyses::none() : PreservedAnalyses::all();
}
