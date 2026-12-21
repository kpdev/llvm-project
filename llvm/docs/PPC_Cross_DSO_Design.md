# PPC Cross-DSO Support for Startup-Loaded Shared Libraries

**Status:** implementation prototype on `pp-extension-v21.1.8` after PR #24, PR #26, PR #27, PR #28, PR #29, PR #30, PR #31 and PR #32, covering versioned v2 cross-DSO metadata, formal canonical identities and layout/signature fingerprints, LP64/LLP64/ILP32 codegen portability, and i386 ELF32 runtime support; not yet a complete or stable ABI.

**Target platform:** x86-64 and i386 ELF, with PIC shared libraries and a PIE/PIC executable. Generated code is also IR/object-emission tested for LLP64 and other ILP32 targets.

**Baseline:** `pp-extension-v21.1.8` after PR #32.

## 1. Supported lifecycle and scope

The target use case is a PPC dispatch domain composed from independently linked ELF DSOs that are loaded as dependencies during normal process startup.

The current language-version contract is:

- Every participating shared library is loaded by the dynamic loader before `main()`.
- Compiler-generated PPC registration constructors run during DSO initialization.
- User-defined startup constructors are ill-formed in PPC mode. This includes functions marked with `__attribute__((constructor))`.
- User PPC dispatch is supported from `main()` onward, after loader initialization has completed.
- A DSO that contributes PPC handlers remains loaded for the process lifetime.

Explicit non-goals are `dlopen()`, late registration, `dlclose()`, deregistration, and unload-safe handler lifetime.

The initial implementation requires the executable and every participating DSO to be built in PIC mode (the executable as PIE). Non-PIC code retains the existing single-link dense-table ABI and cannot contribute stable cross-DSO tag identities.

## 2. Why the old linker table is not a cross-DSO ABI

Clang emits:

- `pp_specs_<Generalization>`: specialization records with a name and `create_spec` function;
- `pp_desc_<Multimethod>`: a default handler and specialization-set start references;
- `pp_impl_<Multimethod>`: handler pointers and specialization marker pointers.

LLD's PPC table pass sees only sections from the current link's `ctx.inputSections`. It assigns dense integer tags from local section order and synthesizes a table whose dimensions are the specialization sets visible to that link.

That mechanism is appropriate when all participating translation units are inputs to one link. It cannot make a handler in an already-linked DSO appear in another DSO's table. Independently linked DSOs also cannot assume that their dense numeric tags or specialization-set lengths agree.

## 3. Initial owner-local registry design

PR #24 takes the per-owner-registry approach rather than adding a separate mandatory runtime DSO.

The DSO that defines a multimethod's default handler owns that method's registry:

1. Clang emits a method-specific registration function in the owner DSO.
2. The registration symbol follows the owner's ELF visibility. Hidden/internal methods do not become cross-DSO extension points.
3. Each specialized handler in a contributor DSO gets a compiler-generated initialization function.
4. That initialization function calls the owner's exported registration API with the handler pointer and the specialization identity for every dispatch axis.
5. The owner dispatcher scans its registry for an exact dispatch tuple. It invokes the matching handler or calls the original default implementation if no exact tuple is registered.

The registry is stored in the owner DSO. Its nodes are linked in during startup and are never removed. Registration checks for duplicate tag tuples and reports a diagnostic on `stderr` (flushed before termination) instead of making duplicate resolution depend on DSO load order. For unique tuples, insertion order does not change the lookup result. Multi-parameter tuple order is preserved.

A contributor must have a link-time dependency on the owner DSO so the registration symbol is available and the owner remains loaded. A specialized-only DSO emits a placeholder local PPC descriptor for LLD's legacy metadata pass; PIC dispatch does not consult that DSO-local table.

LLD's legacy PIC dispatch-table pass supports ELF32 REL targets such as i386 as well as x86-64 ELF64 RELA. On REL targets, table cells are PROGBITS and store the relocation addend (`R_386_RELATIVE` for locally bound handlers or zero for `R_386_32` symbol relocations); on RELA targets, table cells remain `SHT_NOBITS` with addends carried in `.rela.dyn`.

## 4. Specialization identities and object layout

For PIC code, Clang derives a deterministic 64-bit FNV-1a tag from the compiler's PPC specialization identifier. The unspecialized generalization value remains zero. The synthetic `__pp_specialization_type` field is widened from `int` to fixed-width 64-bit `long long` (rather than LP64-only `long`), so all participating modules must be rebuilt together and object layout is consistent across LP64 and LLP64 targets.

This is a deliberate PPC object-layout/ABI change. Objects and DSOs compiled with an older tag layout are not ABI-compatible with this implementation. Non-PIC code continues to use LLD's dense local values, widened to the new field type. The synthesized `spec_index_cmp` builtin also returns `long long` so a matching 64-bit tag is not truncated; code assigning its result to `int` must be updated. The registry symbols carry a `v2` name suffix (`__pp_register_handler_v2_*`, `__pp_register_spec_v2_*`, `__pp_spec_registry_head_v2_*`) and generated registration code validates `kPPMetadataABIVersion = 2` at startup.

**This identity scheme is still provisional, but v2 adds validation.** Specialization records carry a formal canonical qualified name alongside the 64-bit tag, plus a layout fingerprint derived from the target data layout (size, alignment, field offsets, nested record names/layouts, and pointer width/alignment). Handler registration carries a fingerprint of the method's LLVM function signature (return type, parameter types, vararg). Registration rejects tag collisions with different canonical names, matching canonical names with different layouts, method signature mismatches, and metadata ABI version mismatches with diagnostics on `stderr` before terminating.

Canonical specialization names follow these rules:

- A generalization's canonical name is its source-level record identifier (for example `Figure`).
- A specialization's canonical name is its generalization followed by its specialization components separated by `.` (for example `Figure.Circle`).
- Nested specialization paths flatten into additional dotted components, omitting the repeated concrete tail type name at each nested boundary (for example `Figure.simple.rect` for the internal record `__pp_struct_Figure__simple____pp_struct_SimpleFigure__rect`).
- A pointer specialization component renders the compiler's `_pp_ptr` suffix as `*` (for example `Figure.Circle*`).
- Internal record and symbol names remain `__pp_struct_...`; the component separators `__`, the nested-record marker `____pp_struct_`, and the trailing pointer suffix `_pp_ptr` are reserved encodings in the canonical-name grammar.

The synthetic tag-collision regression test rewrites specialization metadata to a shared tag and confirms that startup registration diagnoses different canonical names at the same tag. Additional target-specific ABI fingerprints remain future work.

## 5. Cross-DSO specialization enumeration

In PIC code, a specialization may be contributed by the executable or any startup-loaded DSO, and several TUs may redundantly contribute the same specialization through a shared header. For each generalization, Clang therefore emits a startup-populated process-wide specialization registry:

- Each marker record created for the generalization emits an internal registration constructor that supplies its `create_spec` function, stable identity tag, canonical compiler struct name, and layout fingerprint.
- The registry head is a weak, default-visibility, preemptible global (`__pp_spec_registry_head_v2_<Gen>`) of type `{ i64 abi_version, ptr head }`. The first registration initializes the version and every registration validates it; the dynamic loader binds references from the executable and participating DSOs to one shared definition, providing a process-wide registry without a mandatory runtime DSO.
- Registry nodes are `{ next, create_spec, i64 tag, ptr canonical_name, i64 layout_fingerprint }`. Registration inserts nodes in ascending stable-tag order (the base generalization tag 0 first). A duplicate tag is accepted only when both the canonical name and layout fingerprint match (benign repeated header contribution); a differing name reports an identity collision and a differing layout reports an ABI layout mismatch. Enumeration is therefore deduplicated, validated, and independent of DSO load order. The current comparator is deliberately simple and linear.
- `get_spec_size(Generalization)` and `get_spec_ptr(Generalization, index)` traverse this sorted registry in PIC mode. Negative or out-of-range indices return null. Non-PIC code retains the link-local `pp_specs_*` section behavior.

This sharing mechanism relies on normal ELF default-visibility symbol preemption. To keep the registry process-wide when a DSO uses symbolic-binding options such as `-Bsymbolic`, LLD keeps the `__pp_spec_registry_head_v2_*` symbols in the dynamic-list/preemptible set even under those options and omits the `DF_SYMBOLIC` dynamic flag for such outputs, so registry-head references from a `-Bsymbolic` DSO still resolve at load time to the single shared definition. Handler dispatch and registration are unaffected because the handler registry is owner-local and already bound locally within the owner DSO.

## 6. Current compatibility boundaries

The implementation is a startup-loaded PIC prototype. The following areas remain incomplete and must not be inferred as supported merely because the two-DSO dispatch and enumeration paths work:

- v2 adds formal canonical specialization names, layout fingerprints, method signature fingerprints, metadata ABI version validation, and synthetic tag-collision diagnostics; additional target-specific ABI fingerprints remain future work.
- Cross-DSO tests currently cover two- and three-DSO dispatch, direct and transitive dependencies, opposite link orders, multi-axis dispatch, duplicate registration, hidden and protected visibility, protected-owner extension, executable handler interposition, `-Bsymbolic` handler binding, process-wide specialization enumeration including a `-Bsymbolic` contributor DSO, metadata version mismatch, specialization layout mismatch, and method signature mismatch. Broader dependency-order permutations and additional conflicting-interposition combinations still need coverage.
- Symbol-interposition combinations beyond the covered executable handler interposition case remain incomplete.
- Both handler lookup and specialization enumeration use linked lists. A sparse hash-based index or frozen immutable dispatch structures may be appropriate after semantics are fixed.
- The tag field now uses fixed-width 64-bit `long long`; generated allocation sizes use target `size_t`, synthetic tag and record/global alignments derive from the target data layout, pointer/tag conversions are width-aware, and generated libc attributes use target CPU/features rather than hard-coded x86-64 values. Cross-DSO runtime tests now run on x86-64 Linux and on a freestanding i386 Linux PIC executable/DSO configuration; LLP64 and other non-runtime target layouts remain covered by IR-checked and object-emission codegen tests.

## 7. Registration and dispatch semantics

The registry is populated only by loader-run compiler-generated initialization functions. Since user-defined startup constructors are rejected, user code cannot call PPC dispatch while registration is in progress.

A multimethod handler registration with an already-present exact dispatch tuple is an error. The current prototype reports the method on `stderr` and terminates. It does not silently select whichever handler happened to register first. Metadata version and method signature fingerprint mismatches are checked before insertion and reported with distinct diagnostics. For unique handler tuples, prepending to a linked list is order-independent; for specialization enumeration, sorted insertion by stable tag provides order-independent indexing, with canonical-name/layout validation on duplicate tags.

The generated owner dispatcher compares all tag axes in their declared order. On an exact match it calls the registered handler using the owner's method function type; otherwise it calls the cloned default handler. The non-PIC local table path is retained separately for existing single-link executables.

## 8. Implementation and validation plan

The current prototype includes:

1. 64-bit PIC specialization tags and the corresponding object-field layout change.
2. Owner-local method registration functions and startup registration constructors.
3. PIC dispatch through the owner's registry with default-handler fallback.
4. A placeholder descriptor for specialized-only DSO links.
5. Diagnostics on `stderr` for duplicate handler registration before aborting.
6. Cross-DSO specialization enumeration through a preemptible per-generalization registry, with deduplication and deterministic sorted indexing.
7. Versioned v2 metadata ABI with explicit ABI version checks, formal canonical specialization qualified names, layout fingerprints, method signature fingerprints, and deterministic diagnostics for version/signature/layout mismatch and identity collision.
8. Regression tests for two-DSO dispatch, three-DSO direct and transitive-dependency arrangements with link-order permutations, user-defined constructor rejection, hidden and protected owner visibility, protected-owner cross-DSO registration, executable handler interposition, `-Bsymbolic` handler binding, duplicate registration, multi-axis dispatch with opposite link orders, cross-DSO `get_spec_size`/`get_spec_ptr` union enumeration including a `-Bsymbolic` contributor DSO, metadata version mismatch, layout mismatch, signature mismatch, canonical qualified names, synthetic tag-collision identity diagnostics, the v2 metadata IR shape, LLP64/32-bit tag/size_t/layout IR portability, and end-to-end i386 ELF32 cross-DSO PIC runtime/table relocation coverage.

Before calling cross-DSO support complete, the project still needs:

1. Any additional target-specific ABI fingerprints beyond the current layout/signature fingerprints.
2. Broader interposition/visibility/dependency-order tests.
3. Successful complete PPC CodeGen and LLD CI runs on the final implementation.
