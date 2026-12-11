# RUN: llvm-mc -filetype=obj -triple=x86_64-unknown-linux %s -o %t.o
# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-readobj --relocations %t.so | FileCheck %s --check-prefix=CHECK-SHARED
# RUN: ld.lld -pie %t.o -o %t.pie -e pp_start
# RUN: llvm-readobj --relocations %t.pie | FileCheck %s --check-prefix=CHECK-PIE

# A PP dispatch table stores a direct function address. A locally-bound IFUNC
# therefore needs a canonical PLT entry: the table points at that entry, and
# the loader resolves the entry through IRELATIVE.

.text
.globl pp_ifunc_handler
.hidden pp_ifunc_handler
.type pp_ifunc_handler,@gnu_indirect_function
pp_ifunc_handler:
  leaq pp_ifunc_impl(%rip), %rax
  ret
.size pp_ifunc_handler, .-pp_ifunc_handler

.type pp_ifunc_impl,@function
pp_ifunc_impl:
  ret
.size pp_ifunc_impl, .-pp_ifunc_impl

.type pp_create_T,@function
pp_create_T:
  ret
.size pp_create_T, .-pp_create_T

.globl pp_start
.type pp_start,@function
pp_start:
  ret
.size pp_start, .-pp_start

.section .rodata,"a",@progbits
.Lpp_spec_name:
.asciz "T"

.section pp_specs_T,"aw",@progbits
.globl __pp_marker_T
__pp_marker_T:
.quad .Lpp_spec_name
.quad pp_create_T

.section pp_desc_probe,"aw",@progbits
.quad 0
.quad __start_pp_specs_T

.section pp_impl_probe,"aw",@progbits
.quad pp_ifunc_handler
.quad __pp_marker_T

# CHECK-SHARED: Section ({{.*}}) .rela.dyn {
# CHECK-SHARED: R_X86_64_RELATIVE
# CHECK-SHARED: Section ({{.*}}) .rela.plt {
# CHECK-SHARED: R_X86_64_IRELATIVE

# CHECK-PIE: Section ({{.*}}) .rela.dyn {
# CHECK-PIE: R_X86_64_RELATIVE
# CHECK-PIE: Section ({{.*}}) .rela.plt {
# CHECK-PIE: R_X86_64_IRELATIVE
