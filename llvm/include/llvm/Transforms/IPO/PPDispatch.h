//===- PPDispatch.h - Optimize PP multimethod calls --------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TRANSFORMS_IPO_PPDISPATCH_H
#define LLVM_TRANSFORMS_IPO_PPDISPATCH_H

#include "llvm/IR/PassManager.h"

namespace llvm {

/// Expose PP dispatch at calls marked with !pp.call.candidate. Its single
/// MDString operand names a speculative handler, or is empty for a partially
/// concrete tuple. Neither the name nor the source types prove runtime tags.
/// Loads of object tags are marked with !pp.dispatch.tag !{}.
class PPDispatchPass : public PassInfoMixin<PPDispatchPass> {
public:
  PreservedAnalyses run(Module &M, ModuleAnalysisManager &);
};

} // namespace llvm

#endif // LLVM_TRANSFORMS_IPO_PPDISPATCH_H
