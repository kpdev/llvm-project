//===-- PPStruct.cpp --------------------------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PPStruct.h"

#include "Plugins/TypeSystem/Clang/TypeSystemClang.h"
#include "lldb/Target/Target.h"
#include "lldb/Utility/ConstString.h"
#include "llvm/ADT/StringRef.h"

#include <vector>

using namespace lldb;
using namespace lldb_private;

namespace {

// Field names synthesized by the PP extension. They describe the
// specialization chain in memory and are not part of the source-level record.
constexpr llvm::StringLiteral kPPHeadField = "__pp_head";
constexpr llvm::StringLiteral kPPTailField = "__pp_tail";
constexpr llvm::StringLiteral kPPSpecTypeField = "__pp_specialization_type";
constexpr llvm::StringLiteral kPPStructPrefix = "__pp_struct_";

bool IsHiddenPPField(ConstString name) {
  llvm::StringRef n(name.GetStringRef());
  return n == kPPHeadField || n == kPPTailField || n == kPPSpecTypeField;
}

bool IsPPStructValueObject(ValueObject &valobj) {
  CompilerType type = valobj.GetCompilerType();
  if (!type)
    return false;
  // GetTypeName returns the raw (mangled) name, unlike GetDisplayTypeName
  // which is canonicalized for presentation.
  llvm::StringRef name(type.GetTypeName().GetStringRef());
  return name.starts_with(kPPStructPrefix);
}

class PPStructFrontend : public SyntheticChildrenFrontEnd {
public:
  explicit PPStructFrontend(ValueObject &valobj)
      : SyntheticChildrenFrontEnd(valobj) {
    if (m_backend.GetTargetSP())
      Update();
  }

  llvm::Expected<uint32_t> CalculateNumChildren() override {
    return static_cast<uint32_t>(m_children.size());
  }

  ValueObjectSP GetChildAtIndex(uint32_t idx) override {
    if (idx >= m_children.size())
      return ValueObjectSP();
    return m_children[idx];
  }

  llvm::Expected<size_t> GetIndexOfChildWithName(ConstString name) override {
    for (size_t i = 0; i < m_children.size(); ++i)
      if (m_children[i]->GetName() == name)
        return i;
    return llvm::createStringError("type has no child named '%s'",
                                   name.AsCString());
  }

  lldb::ChildCacheState Update() override;

private:
  /// Append the source-level fields of \p obj to m_children, descending into
  /// the generated head/tail chain where present.
  void Collect(ValueObjectSP obj);

  std::vector<ValueObjectSP> m_children;
};

void PPStructFrontend::Collect(ValueObjectSP obj) {
  if (!obj || !obj->GetCompilerType())
    return;

  // Specialization levels wrap their fields in a synthesized `__pp_head`
  // record and link to the next level through `__pp_tail`. The generalization
  // itself (and the final tail record) has neither and stores its fields
  // directly.
  if (ValueObjectSP head = obj->GetChildMemberWithName(kPPHeadField)) {
    uint32_t num_head_children = head->GetNumChildrenIgnoringErrors();
    for (uint32_t i = 0; i < num_head_children; ++i) {
      ValueObjectSP child = head->GetChildAtIndex(i);
      if (!child || IsHiddenPPField(child->GetName()))
        continue;
      m_children.push_back(child->Clone(child->GetName()));
    }

    if (ValueObjectSP tail = obj->GetChildMemberWithName(kPPTailField)) {
      // A tail is either the next specialization level (a wrapper record that
      // itself has `__pp_head`) or the plain base record with source fields.
      Collect(tail);
    }
    return;
  }

  // Plain record: expose every field except the synthetic ones.
  uint32_t num_children = obj->GetNumChildrenIgnoringErrors();
  for (uint32_t i = 0; i < num_children; ++i) {
    ValueObjectSP child = obj->GetChildAtIndex(i);
    if (!child || IsHiddenPPField(child->GetName()))
      continue;
    m_children.push_back(child->Clone(child->GetName()));
  }
}

lldb::ChildCacheState PPStructFrontend::Update() {
  m_children.clear();
  if (!IsPPStructValueObject(m_backend))
    return lldb::ChildCacheState::eRefetch;
  Collect(m_backend.GetSP());
  return lldb::ChildCacheState::eRefetch;
}

} // namespace

SyntheticChildrenFrontEnd *formatters::PPStructSyntheticFrontEndCreator(
    CXXSyntheticChildren *, ValueObjectSP valobj_sp) {
  if (valobj_sp)
    return new PPStructFrontend(*valobj_sp);
  return nullptr;
}
