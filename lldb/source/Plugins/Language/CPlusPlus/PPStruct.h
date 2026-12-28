//===-- PPStruct.h ----------------------------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLDB_SOURCE_PLUGINS_LANGUAGE_CPLUSPLUS_PPSTRUCT_H
#define LLDB_SOURCE_PLUGINS_LANGUAGE_CPLUSPLUS_PPSTRUCT_H

#include "lldb/DataFormatters/TypeSynthetic.h"
#include "lldb/lldb-forward.h"

namespace lldb_private {
namespace formatters {

/// Synthetic children provider for PP (procedural-parametric) extension
/// records. It flattens the generated `__pp_head` / `__pp_tail`
/// specialization chain back into the logical fields of the record and hides
/// the synthetic `__pp_specialization_type` tag field.
SyntheticChildrenFrontEnd *
PPStructSyntheticFrontEndCreator(CXXSyntheticChildren *,
                                 lldb::ValueObjectSP valobj_sp);

} // namespace formatters
} // namespace lldb_private

#endif // LLDB_SOURCE_PLUGINS_LANGUAGE_CPLUSPLUS_PPSTRUCT_H
