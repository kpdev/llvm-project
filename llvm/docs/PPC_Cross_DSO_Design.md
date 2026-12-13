# PPC Cross-DSO Support for Startup-Loaded Shared Libraries

**Status:** implementation prototype in PR #24; not yet a complete or stable ABI.  
**Target platform:** x86-64 ELF, with PIC shared libraries and a PIE/PIC executable.  
**Baseline:** `pp-extension-v21.1.8` after PR #23.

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

The registry is stored in the owner DSO. Its nodes are linked in during startup and are never removed. Registration checks for duplicate tag tuples and terminates deterministically instead of making duplicate resolution depend on DSO load order. For unique tuples, insertion order does not change the lookup result. Multi-parameter tuple order is preserved.

A contributor must have a link-time dependency on the owner DSO so the registration symbol is available and the owner remains loaded. A specialized-only DSO emits a placeholder local PPC descriptor for LLD's legacy metadata pass; PIC dispatch does not consult that DSO-local table.

## 4. Specialization identities and object layout

For PIC code, Clang derives a deterministic 64-bit FNV-1a tag from the compiler's PPC specialization identifier. The unspecialized generalization value remains zero. The synthetic `__pp_specialization_type` field is widened from `int` to LP64 `long`, so all participating modules must be rebuilt together.

This is a deliberate PPC object-layout/ABI change. Objects and DSOs compiled with the previous 32-bit tag layout are not ABI-compatible with this implementation. Non-PIC code continues to use LLD's dense local values, widened to the new field type. The synthesized `spec_index_cmp` builtin also returns `long` so a matching 64-bit tag is not truncated; code assigning its result to `int` must be updated. The owner registry symbols carry a `v1` name prefix to make this prototype ABI distinguishable from future revisions.

**This identity scheme is still provisional.** The current PPC naming model is not a complete canonical identity system, and the prototype does not yet perform a comprehensive cross-DSO layout fingerprint check. Hash collisions or same-named but ABI-incompatible record definitions must be rejected by a future versioned descriptor/registration contract before this can be treated as a stable ABI.

## 5. Current compatibility boundaries

The implementation in PR #24 is specifically a multimethod-dispatch milestone. The following areas remain incomplete and must not be inferred as supported merely because the two-DSO dispatch path works:

- `get_spec_ptr` and `get_spec_size` still enumerate the local link's `pp_specs_*` section; they do not yet expose a process-wide union of specializations contributed by other DSOs.
- Comprehensive generalization layout fingerprints and complete method call-signature validation are not yet implemented.
- The initial runtime test covers one owner DSO and one contributing DSO. Three-DSO, transitive-dependency, and load-order permutation tests remain to be added.
- Protected/default/hidden visibility behavior and all symbol-interposition combinations need additional tests.
- The registry uses a linked list, prioritizing a small initial implementation over optimized lookup. A sparse hash-based index may be appropriate after semantics are fixed.

## 6. Registration and dispatch semantics

The registry is populated only by loader-run compiler-generated initialization functions. Since user-defined startup constructors are rejected, user code cannot call PPC dispatch while registration is in progress.

A registration with an already-present exact dispatch tuple is an error. The current prototype reports the method and terminates. It does not silently select whichever handler happened to register first. For unique tuples, prepending to a linked list is order-independent.

The generated owner dispatcher compares all tag axes in their declared order. On an exact match it calls the registered handler using the owner's method function type; otherwise it calls the cloned default handler. The non-PIC local table path is retained separately for existing single-link executables.

## 7. Implementation and validation plan

PR #24 currently includes:

1. 64-bit PIC specialization tags and the corresponding object-field layout change.
2. Owner-local method registration functions and startup registration constructors.
3. PIC dispatch through the owner's registry with default-handler fallback.
4. A placeholder descriptor for specialized-only DSO links.
5. A two-DSO runtime test and a negative test for user-defined startup constructors.

Before calling cross-DSO support complete, the project still needs:

1. A versioned metadata ABI with stable canonical type and method identities, layout/signature fingerprints, and collision diagnostics.
2. A process-wide or owner-specific specialization enumeration API for `get_spec_ptr`/`get_spec_size`.
3. Two- and three-DSO tests, including transitive dependencies and load-order permutations.
4. Visibility, `-Bsymbolic`, duplicate-registration, ABI-mismatch, and multi-axis dispatch tests.
5. Successful complete PPC CodeGen and LLD CI runs.

