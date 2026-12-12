# Shared object used by pp-table-runtime-interposition.s. Its handler has
# default visibility, so the executable may interpose it unless -Bsymbolic
# is used for the shared-object link.

.text
.globl pp_default_handler
.type pp_default_handler,@function
pp_default_handler:
.Lpp_dso_handler:
  ret
.size pp_default_handler, .-pp_default_handler

.globl pp_get_table_cell
.type pp_get_table_cell,@function
pp_get_table_cell:
  leaq __start_pp_table_probe(%rip), %rax
  movq (%rax), %rax
  ret
.size pp_get_table_cell, .-pp_get_table_cell

.globl pp_get_local_handler
.type pp_get_local_handler,@function
pp_get_local_handler:
  leaq .Lpp_dso_handler(%rip), %rax
  ret
.size pp_get_local_handler, .-pp_get_local_handler

.type pp_create_T,@function
pp_create_T:
  ret
.size pp_create_T, .-pp_create_T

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
.quad pp_default_handler
.quad __pp_marker_T
