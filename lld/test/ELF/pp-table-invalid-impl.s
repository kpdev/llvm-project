# RUN: llvm-mc -filetype=obj -triple=x86_64-unknown-linux %s -o %t.o
# RUN: not ld.lld %t.o -o %t 2>&1 | FileCheck %s

.section .rodata,"a",@progbits
.Lpp_spec_name:
.asciz "void"

.text
.globl pp_create_spec
.type pp_create_spec,@function
pp_create_spec:
  ret

.section pp_specs_T,"a",@progbits
.globl __pp_marker_T
__pp_marker_T:
.quad .Lpp_spec_name
.quad pp_create_spec

.section pp_desc_bad,"a",@progbits
.quad 0
.quad __start_pp_specs_T

.section pp_impl_bad,"a",@progbits
.byte 0

# CHECK: is not a multiple of the PPC implementation record size 16
