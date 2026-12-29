# PPC LLDB Support Roadmap

Tracking issue: https://github.com/kpdev/llvm-project/issues/37

## Done

1. **Type presentation** (PR #36): canonical display names
   (`Figure.Circle` instead of `__pp_struct_Figure__Circle`), a synthetic
   children provider (`PPStruct`) that flattens the generated
   `__pp_head` / `__pp_tail` specialization chain and hides the synthetic
   machinery, and an API test under `lldb/test/API/lang/c/pp-struct`.

## Next steps

2. **Runtime tag display + dynamic type resolution**
   - Show the runtime `__pp_specialization_type` tag in `frame variable`
     (synthetic `tag` child).
   - Map tags back to specialization identities. Short term: consult the
     inferior's `__pp_tagval_*` / `__pp_marker_*` symbols. Long term
     (upstream-worthy): emit the mapping into DWARF from clang.
   - Hook `ValueObject::GetDynamicType()` so `frame variable` shows the
     actual (dispatch-relevant) specialization, like C++ vtable dynamic
     types.

3. **Breakpoints and symbols for multimethods**
   - Demangle PP identifiers (helpers live in
     `clang/Basic/PPIdentifier.h`): `__pp_mm_1_VisitFigure`,
     `__pp_...__pp_spec` specializations, `create_specX`.
   - `breakpoint set -n` on generalizations and specializations;
     source-level names in backtraces.
   - Step-into dispatch: skip the generated lookup loop
     (`pp.lookup` / `pp.check` / `pp.dispatch`) and land in the matched
     handler; hide dispatch prologue frames.

4. **Expressions with PP syntax**
   - `expr` / `p` for `visit<&obj>()`, `create_spec(Figure)`,
     `init_spec(...)`, `obj->@`; at minimum resolve mangled entry points.

5. **Housekeeping**
   - Unit test for `CanonicalizePPTypeNames` (the `_pp_ptr` -> `*` path is
     currently untested).
   - `type lookup Figure.Circle` support: the TypeScavenger /
     `DumpTypeDescription` path still prints raw `__pp_struct_...` names.
   - Cross-DSO: inspect per-owner handler registries
     (`__pp_registry_head_v2_*`).
