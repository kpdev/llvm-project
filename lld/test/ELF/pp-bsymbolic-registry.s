# REQUIRES: x86
# RUN: llvm-mc -filetype=obj -triple=x86_64-unknown-linux %s -o %t.o
# RUN: ld.lld -shared -Bsymbolic %t.o -o %t.so
# RUN: llvm-readobj --dynamic-table --relocations --dyn-symbols %t.so | FileCheck %s

# PPC cross-DSO specialization registry heads are process-wide state. Even
# with -Bsymbolic, references to the registry head must remain dynamically
# interposable so independently linked DSOs share one registry.

.text
.globl pp_get_registry_head
.type pp_get_registry_head,@function
pp_get_registry_head:
  movq __pp_spec_registry_head_v2_Figure@GOTPCREL(%rip), %rax
  ret
.size pp_get_registry_head, .-pp_get_registry_head

.data
.globl __pp_spec_registry_head_v2_Figure
.type __pp_spec_registry_head_v2_Figure,@object
__pp_spec_registry_head_v2_Figure:
  .quad 0
  .quad 0
.size __pp_spec_registry_head_v2_Figure, 16

# CHECK: DynamicSection [
# CHECK-NOT: SYMBOLIC
# CHECK: Section ({{.*}}) .rela.dyn {
# CHECK: R_X86_64_GLOB_DAT __pp_spec_registry_head_v2_Figure
# CHECK: Name: __pp_spec_registry_head_v2_Figure
