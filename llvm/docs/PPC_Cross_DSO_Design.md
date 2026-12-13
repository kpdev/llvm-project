# PPC Cross-DSO Support for Startup-Loaded Shared Libraries

**Status:** architecture investigation; implementation not started.  
**Target baseline:** `pp-extension-v21.1.8` after PR #22.  
**Initial platform:** x86-64 ELF, consistent with the existing PIC implementation.

## 1. Scope

The current PPC version is intended to support generalizations, specializations, and multimethod implementations contributed by independently linked shared libraries that are loaded as dependencies during normal process startup.

Explicitly out of scope:

- `dlopen()` and other late-loading mechanisms.
- `dlclose()` and unloading a contributing DSO.
- Dispatch from user-defined startup constructors. Such constructors are ill-formed in this PPC version.
- Runtime registration after `main()` begins.

Compiler/runtime-generated initialization used to register PPC metadata is permitted. All participating metadata must be registered before `main()`; normal dispatch is supported from `main()` onward.

## 2. Current implementation and why it cannot compose DSOs

Clang currently emits three principal kinds of linker metadata:

- `pp_specs_<Generalization>`: specialization records containing a name and a `create_spec` function.
- `pp_desc_<Multimethod>`: a default handler and references to the specialization-set start symbols for each dispatch axis.
- `pp_impl_<Multimethod>`: handler pointers and references to specialization markers for each dispatch axis.

LLD's `createPPTables()` collects these sections from the current link's `ctx.inputSections`, defines absolute `__pp_tagval_*` symbols from the section order, and synthesizes one `pp_table_<Multimethod>` per descriptor. The table dimensions are the specialization-set sizes visible to that link.

The generated Clang dispatcher independently computes the flattened table index using:

1. the object's integer `__pp_specialization_type` tag;
2. the number of records between `__start_pp_specs_<Generalization>` and `__stop_pp_specs_<Generalization>`; and
3. the Cartesian-product indexing rule for multiple dispatch parameters.

This is sound when all relevant translation units are inputs to one LLD link. It is not a cross-DSO ABI:

- Linking a DSO does not add its custom input sections to the `ctx.inputSections` of another DSO's link.
- Each DSO therefore computes its own specialization-set size and numeric tag numbering.
- A dispatch table built in one DSO cannot contain a handler that was only present in another DSO's independent link.
- A specialization-only DSO can currently be rejected by LLD as an orphan `pp_impl_*` section because its link has no matching `pp_desc_*` record.

The baseline regression `clang/test/CodeGen/pp-cross-dso-baseline.c` captures the orphan-implementation diagnostic from the current implementation.

**Conclusion:** exporting the existing `pp_table_*` symbol or changing its relocation type is not sufficient. The metadata and dispatch identity model must become composable across separately linked DSOs.

## 3. Requirements

The startup-loaded cross-DSO ABI must provide:

1. A generalization may be owned/defined in one DSO.
2. Other startup-loaded DSOs may contribute specializations to it.
3. Other startup-loaded DSOs may contribute multimethod handlers for those specializations.
4. The executable and participating DSOs observe the same combined dispatch domain.
5. Registration is complete before `main()`.
6. The result is independent of DSO load order.
7. Multiple dispatch parameters retain the existing specificity and fallback semantics.
8. Duplicate, conflicting, ambiguous, or ABI-incompatible registrations produce deterministic diagnostics.
9. Existing ELF visibility and symbol-interposition rules remain explicit.
10. The runtime and metadata ABI is versioned and validates incompatible modules.

Because user-defined startup constructors are ill-formed, user code cannot dispatch while compiler-generated registration is in progress. Registration itself must nevertheless be safe regardless of the order in which DSO initialization functions execute.

## 4. Candidate architecture

### 4.1 Per-DSO metadata registration

Keep metadata contributions associated with the DSO that contains them. Each DSO registers its own generalization, specialization, multimethod, and handler records through compiler/runtime-generated initialization.

A candidate runtime entry point is:

```c
void __pp_register_module(const struct PPModuleDescriptor *);
```

The module descriptor should carry an ABI version and references to the DSO's metadata records. The implementation can use per-DSO section boundaries or explicit arrays emitted by Clang/LLD. The registration operation must be idempotent for duplicate COMDAT/ODR records and must not require other DSOs to have registered first.

A single process-wide registry is required by this particular design. It must have one process-wide instance (for example, a shared PPC runtime library); statically embedding independent copies into each DSO would not work. The per-owner registry design in section 4.2 is an alternative and does not require this common registry.

### 4.2 Per-owner registries (alternative to a common runtime DSO)

A second architecture is to place registration state in the DSO that owns the relevant entity:

- The generalization-owning DSO exports a registration API and owns the specialization registry for that generalization.
- The DSO that defines a multimethod's default implementation owns its handler registry and exports a method-specific registration API.
- A contributor DSO emits references to those owner APIs and registers its type/handler records from compiler-generated initialization.
- The method wrapper in the owning DSO queries its own method registry; it does not need to discover every loaded DSO.

This avoids requiring every PPC program to link a separate common runtime DSO. It does, however, require exported owner-side registration symbols, strong linkage/visibility rules, and a well-defined owner for each externally visible generalization and multimethod. Contributor DSOs must have a dependency path that makes the owner DSO available at startup. Internal-linkage generalizations and methods cannot be extended across DSOs.

Registration order can remain irrelevant if owner registries accept commutative contributions and dispatch starts only after startup initialization has completed. A registry can be frozen on first dispatch from application code.

This design should be compared with a single common runtime registry. The common runtime centralizes identity validation and multi-axis lookup but introduces a shared runtime dependency and packaging/link-driver work. Per-owner registries reduce packaging requirements but distribute registry code and ABI entry points across owner DSOs. A hybrid is also possible: one common runtime implementation with registries keyed by owner descriptors.

### 4.3 Stable cross-DSO identities


The current numeric tag is assigned by the linker from local section order. It must not be used as a globally meaningful identity.

The ABI needs identities for:

- a generalization, including a canonical qualified name and an ABI/layout fingerprint;
- each specialization within that generalization;
- a multimethod, including its logical name and complete dispatch/call signature.

Two representations deserve evaluation:

**Stable numeric identities.** Clang emits a deterministic identity derived from canonical type/method identity. Registration retains the full identity material and detects hash collisions and ABI mismatches. The object tag field would need a sufficiently wide representation; the current integer tag and dense table index cannot simply be reused.

**Descriptor references.** The object's tag field contains a pointer to a DSO-local type descriptor. The runtime canonicalizes different descriptor addresses using a stable identity and ABI fingerprint. This avoids relying on a link-local numeric tag, but changes the tag field to a pointer-sized ABI representation and requires descriptor relocations.

The design implementation must choose one representation and document its object-layout and compatibility consequences. Stable IDs must not rely on unqualified record names alone: the current mangling uses short record names, which are insufficient to distinguish same-named types in different namespaces or modules.

### 4.4 Runtime multimethod registry and dispatch

Each DSO contributes method descriptors and handler records. For a common-runtime design, the registry combines them by stable multimethod identity and the tuple of specialization identities for each dispatch axis. For the per-owner design, the equivalent registry lives in the DSO that owns the method's default implementation.

The registry must preserve:

- one well-defined default handler per method;
- exact specialization-tuple matching;
- the existing multi-parameter tuple ordering;
- deterministic duplicate-handler and missing-handler behavior.

A candidate fast path is to build immutable per-method dispatch structures from all registrations, then use a generated dispatcher stub that queries or indexes the process-wide registry. Because registration is startup-only, the registry can be frozen on the first supported dispatch (or through an explicit post-registration phase) and needs no update/removal path after `main()`.

The implementation should compare a dense table with a sparse tuple map. Dense tables preserve the current lookup shape but may retain the Cartesian-product memory cost. Sparse tables reduce memory for large multi-parameter products but add lookup overhead.

### 4.5 Startup lifecycle

Compiler-generated registration functions are emitted into each participating executable/DSO. They call the common runtime registration API during normal ELF initialization.

Registration must be a commutative/merge operation: DSO initialization order must not affect identities, duplicate detection, or the final dispatch result.

No user-defined startup constructor may invoke PPC dispatch in this language version. The selected registry implementation may finalize its state on the first dispatch after process startup, once all loader initialization functions have completed.

A DSO that contributes handlers remains loaded for the process lifetime. There is no unregister or unload protocol in this version.

## 5. ABI questions to resolve before implementation

1. Should object tags remain link-independent integer IDs (with a defined width and collision policy), become pointers to per-DSO type descriptors, or be assigned densely by a startup-frozen owner registry? The current injected field is `int`, and LLD currently supplies link-local dense values; neither property can be assumed to remain valid without an explicit design.
2. What canonical type identity and layout fingerprint are required to reject incompatible definitions?
3. How are generalizations with internal linkage treated? They should remain local to their link unit unless explicitly exported.
4. What constitutes a multimethod identity when non-dispatch parameters, return types, calling conventions, or overloads differ?
5. Does the default handler belong exclusively to the generalization owner, and how are missing or multiple defaults diagnosed?
6. How are hidden/protected/default-visible type descriptors and handlers exposed or retained?
7. Which part of the ABI is emitted by Clang, synthesized by LLD, and owned by the runtime?
8. How does the runtime library guarantee one process-wide registry instance?
9. What is the registration failure policy before `main()` (diagnostic to stderr plus process termination, or another defined mechanism)?
10. How are version mismatches between the compiler-generated metadata and runtime handled?

## 6. Implementation sequence

1. Land the two-DSO baseline test and this architecture note.
2. Resolve type/method identity, object-tag representation, and runtime packaging.
3. Specify versioned module/generalization/specialization/multimethod descriptors.
4. Implement the common runtime registry and validation.
5. Emit per-DSO registration records and generated initialization from Clang/LLD.
6. Replace link-local dense-tag dispatch with the cross-DSO lookup path.
7. Add end-to-end tests for two and three DSOs, direct and transitive dependencies, load-order permutations, multiple dispatch axes, duplicate/conflicting registrations, and ELF visibility/interposition.
8. Verify registration completes before `main()`; add a negative diagnostic test for user-defined startup constructors.
9. Run the complete PPC CodeGen and LLD regression suites.

## 7. Non-goals

- `dlopen()` / late registration.
- `dlclose()` / deregistration and unload-safe handler lifetime.
- User-defined startup constructors.
- Non-x86-64 ELF PIC targets in the first cross-DSO milestone.
