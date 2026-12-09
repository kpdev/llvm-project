# PPC LLD PIC Support: Architecture Investigation

**Status:** source-level investigation; no implementation changes yet  
**Repository base:** `pp-extension-v21.1.8` at `ee828e4361c76e95c8012febe5eb1761eb66c16c`  
**Initial implementation target:** x86-64 ELF, one executable or one shared object containing the complete PPC link unit

## Executive conclusion

The least disruptive first implementation is to preserve the current pointer-sized dispatch-table ABI and make LLD populate the table through ELF dynamic relocations when producing position-independent output.

For PIC output:

- Make each `pp_table_<method>` synthetic section `SHT_NOBITS`, `SHF_ALLOC | SHF_WRITE`.
- Do not write link-time absolute handler addresses into the table.
- Queue one dynamic relocation for every populated table cell, including cells filled by the default handler.
- Use a symbol-based relocation for preemptible handlers and a relative relocation for non-preemptible handlers.
- Keep the current Clang dispatch sequence initially: load the table start address, index the pointer array, load the function pointer, and call it indirectly.

This approach preserves the current table representation and generated dispatch sequence. Relative-address table entries remain an interesting optimization, but they require a new compiler/linker ABI and careful treatment of ELF symbol interposition.

## 1. Current Clang-to-LLD contract

### 1.1 Metadata emitted by Clang

The relevant implementation is in `clang/lib/CodeGen/CodeGenModule.cpp`.

| Section / symbol | Contents and purpose |
|---|---|
| `pp_specs_<Gen>` | Runtime specialization records: `{ name pointer, create_spec function pointer }`. |
| `pp_impl_<Method>` | Link-time implementation records: `{ handler pointer, marker pointer for each dispatch axis }`. |
| `pp_desc_<Method>` | Link-time descriptor: `{ default handler pointer, __start_pp_specs_<Gen> for each axis }`. |
| `__pp_marker_<Type>` | Identifies a specialization record in a `pp_specs_*` contribution. |
| `__pp_tagval_<Type>` | Linker-defined absolute integer tag value, consumed by Clang as an integer rather than as a runtime address. |
| `__start_pp_specs_<Gen>` / `__stop_pp_specs_<Gen>` | Delimit the runtime specialization records. |
| `__start_pp_table_<Method>` | Address of the linker-generated dispatch table. |

The principal emitters are `PPExtEmitImplRecord`, `PPExtEmitDescRecord`, `PPExtGetOrCreateSpecMarker`, and `PPExtGetTagValue`.

### 1.2 Generated dispatch sequence

`ExtractDefaultPPMMImplementation` clones the original method body as the default handler, then replaces the public method body with a dispatcher. The dispatcher:

1. Reads the specialization tag from each generalized argument.
2. Computes the flattened multidimensional table index. Axis 0 is the most significant axis:
   `index = (tag0 * count1 + tag1) * count2 + tag2 ...`.
3. Obtains `__start_pp_table_<Method>`.
4. Loads the pointer at that index.
5. Calls the loaded function pointer indirectly.

The key implementation is around `PPExtGetTableIndex` and `ExtractDefaultPPMMImplementation` in `CodeGenModule.cpp` (currently around lines 6817 and 7218–7270).

**Implication:** if table cells remain native function pointers, the dispatcher itself does not need a new representation for the first PIC milestone. The table's contents and relocation treatment are the main issue.

### 1.3 Start/stop symbols

The names `pp_specs_*` and `pp_table_*` are deliberately valid C identifiers. LLD's `Writer::addStartStopSymbols` synthesizes `__start_<section>` and `__stop_<section>` for such output sections.

In this LLD version, `-z start-stop-visibility` defaults to `protected` (`Driver.cpp::getZStartStopVisibility`). This is useful for a DSO-local table: internal references to its start/stop symbols should resolve to that DSO's own section. The option can be overridden, so the PIC tests should also cover or explicitly constrain this setting.

## 2. Current LLD limitation

The implementation is in `lld/ELF/PPTable.cpp`.

- `PPTableSection` is currently created as `SHT_PROGBITS`, `SHF_ALLOC | SHF_WRITE`.
- `writeTo` rejects `ctx.arg.isPic`.
- For non-PIC output, each cell receives `record.handler.sym->getVA(...)`.
- Empty cells are filled with the default handler's absolute VA.
- The table index is computed from the final marker VA relative to `__start_pp_specs_*`.
- `verifyTagValues` checks that the final layout agrees with the tag numbering assigned from input-section order.

The current implementation therefore serializes final virtual addresses directly into the table. That is valid for position-dependent output, but those addresses are not valid as-is after a DSO is loaded at an arbitrary base address.

## 3. Recommended first PIC representation: pointer cells + dynamic relocations

### 3.1 Table section

Use the same pattern as LLD's `PPC64LongBranchTargetSection` in `lld/ELF/SyntheticSections.cpp`:

- `SHT_PROGBITS` for non-PIC output.
- `SHT_NOBITS` for PIC output.
- `SHF_ALLOC | SHF_WRITE` in both cases.
- For PIC, leave the cells uninitialized in the file; the dynamic loader fills them.

This is a direct precedent in this LLD tree: the PPC64 long-branch target table is `SHT_NOBITS` for PIC and receives relative dynamic relocations from `PPC64PILongBranchThunk` in `lld/ELF/Thunks.cpp`.

### 3.2 Relocation policy for each handler cell

For x86-64 ELF, the expected initial policy is:

| Handler binding | Dynamic relocation | Reason |
|---|---|---|
| Non-preemptible (hidden/local or otherwise locally bound) | `R_X86_64_RELATIVE` | Loader adds the DSO load bias to the link-time address stored as the relocation addend. |
| Preemptible (normally default-visible in a shared object) | `R_X86_64_64` against the dynamic symbol | Preserves ELF symbol lookup/interposition semantics instead of binding the table permanently to this DSO's definition. |

The LLD target maps `relativeRel` to `R_X86_64_RELATIVE` and `symbolicRel` to `R_X86_64_64` in `lld/ELF/Arch/X86_64.cpp`.

The existing `RelocationBaseSection` API provides the relevant operations:

- `addRelativeReloc(...)` for a non-preemptible symbol.
- `addSymbolReloc(...)` for a relocation against a dynamic symbol.

The PPC64 long-branch implementation is a useful example of `addRelativeReloc`, but it asserts that its destination is non-preemptible. PPC dispatch tables need both paths because handler functions may be preemptible.

The same relocation policy must be applied to:
- explicit implementation cells;
- cells filled with the default handler.

### 3.3 Why not write the absolute addresses and hope for the loader?

A DSO's link-time VA is not its runtime VA. A table cell must either:
- be fixed by a dynamic relocation; or
- contain a position-independent representation that the dispatcher knows how to decode.

Writing a fixed VA into a PIC table without a corresponding dynamic relocation is incorrect.

## 4. Important LLD lifecycle constraint

There is a non-trivial integration detail that rules out a simplistic implementation in `PPTableSection::writeTo`.

1. `createPPTables` is called from `createSyntheticSections` in `lld/ELF/SyntheticSections.cpp`, before `Writer::finalizeSections` computes final symbol preemptibility.
2. `Writer::finalizeSections` calls `demoteSymbolsAndComputeIsPreemptible`.
3. It then merges/partitions and finalizes the dynamic relocation sections.
4. `finalizeAddressDependentContent` runs later.
5. Actual dynamic relocation offsets and addends are computed by `RelocationSection::writeTo` / `DynamicReloc::computeRaw`, after the final addresses are available.

Consequently:

- Dynamic relocations must be **queued before** `.rela.dyn` is merged and its size finalized.
- The decision between symbol-based and relative relocation must be made **after** symbol preemptibility is known.
- Adding relocations from `PPTableSection::writeTo` is too late: the relocation section has already had its size and contents finalized.

### Proposed integration

Introduce a PP-table relocation-planning/finalization pass in `Writer::finalizeSections`, after `demoteSymbolsAndComputeIsPreemptible` and before `part.relaDyn->mergeRels()`.

The pass should:
1. Compute each cell's tag tuple and flattened cell index from the same specialization-section ordering used by `defineTagValues`.
2. Queue the appropriate dynamic relocation against the `PPTableSection` cell offset.
3. Include default-handler relocations for every otherwise-empty cell.
4. Preserve the current final-layout validation: when final addresses are known, recompute the marker tags and reject a link if the final layout disagrees with the precomputed numbering.

This is a better fit than trying to add relocations during `writeTo`. The exact hook and availability of the needed section ordering should be confirmed in the implementation patch. If the linker can reorder `pp_specs_*` contributions in a way that is not knowable at the planning stage, the writer lifecycle will need a more explicit address-dependent PP-table phase before dynamic relocation finalization.

## 5. Why relative-address cells are not the first step

An alternative is to store a signed displacement from the table (or cell) to the handler and change the generated dispatcher to add that displacement to the base address.

Potential advantages:
- local, non-preemptible targets may need no runtime relocation;
- smaller cells may be possible on 64-bit targets;
- fewer loader relocations and less relocation work.

Costs and unresolved semantics:
- Clang's generated table load and indirect call must change in lockstep with LLD's table encoding.
- A fixed relative displacement to a default-visible, preemptible handler would incorrectly bypass ELF interposition.
- Preemptible targets still need a dynamic-linking strategy (for example, a PLT-based representation or another indirection).
- A narrow displacement requires range checks and a defined overflow diagnostic.
- The representation becomes target/ABI-specific unless carefully abstracted.

Recommendation: keep pointer cells for the first working PIC implementation. Measure relocation count and startup cost before considering a second ABI.

## 6. Scope boundary: PIC is not cross-DSO registration

The first milestone should support a complete PPC dispatch domain linked into one executable or one shared object, including multiple translation units contributing metadata to that link.

It should **not** claim that a separately loaded plugin DSO can add specializations to a table already built in another DSO. The current LLD design aggregates input sections during one link. Cross-DSO registration needs a separate runtime ABI/registry, ownership and ordering rules, and a policy for duplicate or late-added handlers.

## 7. Test plan

Add a real shared-library test rather than only compiling with `-fPIC`:

1. Compile at least two PPC translation units with `-fPIC`.
2. Link them into `libpp.so` using `-shared -fuse-ld=lld`.
3. Build a `-fPIE -pie` executable that calls the exported multimethod through the DSO.
4. Exercise explicit handlers and default-handler cells.
5. Include both a locally bound/hidden handler and a default-visible handler so both relocation paths are tested.
6. Run the program and check dispatch results.
7. Inspect the ELF:
   - `pp_table_*` is `NOBITS`, allocated and writable for PIC;
   - `.rela.dyn` contains the expected `R_X86_64_RELATIVE` and symbol-based relocations;
   - there is no `DT_TEXTREL` / text relocation;
   - `__start_pp_table_*` and `__start_pp_specs_*` bind to the intended DSO sections.
8. Test `-z relro` and inspect whether the table actually becomes read-only after relocation. The current custom `pp_table_*` output-section name may not automatically be covered by the default RELRO layout; do not assume it is.
9. Keep the existing non-PIC PPC regression suite green.

Also inspect the relocation footprint of `pp_specs_*`, `pp_impl_*`, and `pp_desc_*`. Their input-section relocations are handled by LLD's ordinary relocation machinery, unlike the synthetic table cells. Some of these sections are primarily linker metadata; whether they can be discarded after table construction is a separate optimization and should not be mixed into the first PIC patch.

## 8. Recommended implementation sequence

1. Add the shared-library test and capture the current failure.
2. Implement PIC table section type and dynamic-relocation planning.
3. Add the writer hook at the correct point in the relocation-finalization lifecycle.
4. Preserve the current pointer-sized table ABI and Clang dispatcher.
5. Validate both preemptible and non-preemptible handler cells, including default cells.
6. Verify ELF relocations, absence of text relocations, runtime behavior, and the RELRO result.
7. Run the full PPC regression suite and review the final diff.

**No implementation code has been changed as part of this investigation.** This document records the source-level findings and proposed design; the lifecycle details and relocation behavior must be validated by the first implementation and its ELF-level tests.
