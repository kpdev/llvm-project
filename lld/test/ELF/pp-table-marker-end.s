# RUN: llvm-mc -filetype=obj -triple=x86_64-unknown-linux %S/Inputs/pp-table-marker-end-first.s -o %t.first.o
# RUN: llvm-mc -filetype=obj -triple=x86_64-unknown-linux %s -o %t.second.o
# RUN: not ld.lld -shared %t.first.o %t.second.o -o %t.so 2>&1 | FileCheck %s

# A marker at the end of the first input section is not a valid marker for
# the first record in the next input section with the same section name.

.section .rodata,"a",@progbits
.Lsecond_name:
.asciz "second"

.text
.globl pp_create_second
.type pp_create_second,@function
pp_create_second:
  ret

.section pp_specs_T,"a",@progbits
.globl __pp_marker_second
__pp_marker_second:
.quad .Lsecond_name
.quad pp_create_second

.section pp_desc_bad,"a",@progbits
.quad 0
.quad __start_pp_specs_T

.text
.globl pp_bad_handler
.type pp_bad_handler,@function
pp_bad_handler:
  ret

.section pp_impl_bad,"a",@progbits
.quad pp_bad_handler
.quad __pp_marker_one_past_end

# CHECK: pp_table_bad: marker __pp_marker_one_past_end is not inside a record in __start_pp_specs_T
