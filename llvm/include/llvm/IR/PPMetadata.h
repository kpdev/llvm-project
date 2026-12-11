//===- PPMetadata.h - PP metadata names ------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_IR_PPMETADATA_H
#define LLVM_IR_PPMETADATA_H

#include "llvm/ADT/StringRef.h"

namespace llvm {

/// Call hint with one MDString operand naming a speculative handler, or an
/// empty string for a partially concrete tuple. This is not a proof of tags.
inline constexpr StringLiteral PPCallCandidateMD = "pp.call.candidate";

/// Empty metadata node marking an object-tag load used for PP dispatch.
/// The marker alone does not establish that the loaded value is available.
inline constexpr StringLiteral PPDispatchTagMD = "pp.dispatch.tag";

/// Marks a load from a read-only LLD PP table indexed by the ordered object
/// tags. Operands: implementation section name and number of axes.
inline constexpr StringLiteral PPDispatchTableMD = "pp.dispatch.table";

} // namespace llvm

#endif // LLVM_IR_PPMETADATA_H
