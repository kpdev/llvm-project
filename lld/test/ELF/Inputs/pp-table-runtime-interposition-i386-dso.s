# Shared object used by pp-table-runtime-interposition-i386.s. Its handler has
# default visibility, so the executable may interpose it unless -Bsymbolic
# is used for the shared-object link.

.text
.globl pp_default_handler
.type pp_default_handler,@function
pp_default_handler:
.Lpp_dso_handler:
  retl
.size pp_default_handler, .-pp_default_handler

.globl pp_get_table_cell
.type pp_get_table_cell,@function
pp_get_table_cell:
  calll .Lgetpc0
.Lgetpc0:
  popl %ecx
.Ltmp0:
  addl $_GLOBAL_OFFSET_TABLE_+(.Ltmp0-.Lgetpc0), %ecx
  movl __start_pp_table_probe@GOT(%ecx), %eax
  movl (%eax), %eax
  retl
.size pp_get_table_cell, .-pp_get_table_cell

.globl pp_get_local_handler
.type pp_get_local_handler,@function
pp_get_local_handler:
  calll .Lgetpc1
.Lgetpc1:
  popl %ecx
.Ltmp1:
  addl $_GLOBAL_OFFSET_TABLE_+(.Ltmp1-.Lgetpc1), %ecx
  movl pp_default_handler@GOT(%ecx), %eax
  retl
.size pp_get_local_handler, .-pp_get_local_handler

.type pp_create_T,@function
pp_create_T:
  retl
.size pp_create_T, .-pp_create_T

.section .rodata,"a",@progbits
.Lpp_spec_name:
  .asciz "T"

.section pp_specs_T,"aw",@progbits
.globl __pp_marker_T
__pp_marker_T:
  .long .Lpp_spec_name
  .long pp_create_T

.section pp_desc_probe,"aw",@progbits
  .long 0
  .long __start_pp_specs_T

.section pp_impl_probe,"aw",@progbits
  .long pp_default_handler
  .long __pp_marker_T
