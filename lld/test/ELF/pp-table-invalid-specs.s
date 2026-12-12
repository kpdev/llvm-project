# RUN: llvm-mc -filetype=obj -triple=x86_64-unknown-linux %s -o %t.o
# RUN: not ld.lld -shared %t.o -o %t.so 2>&1 | FileCheck %s

# Specialization-set name relocations must identify valid, unique pointer
# fields within the pp_specs section. Reject duplicates and out-of-range
# offsets instead of silently ignoring malformed metadata.

.section .rodata,"a",@progbits
.Lpp_spec_name:
.asciz "T"

.text
.type pp_create_T,@function
pp_create_T:
  ret
.size pp_create_T, .-pp_create_T

.section pp_specs_T,"aw",@progbits
.globl __pp_marker_T
__pp_marker_T:
.quad .Lpp_spec_name
.quad pp_create_T
# Duplicate the relocation for the name field.
.reloc 0, R_X86_64_64, .Lpp_spec_name
# This relocation is one pointer past the end of the section.
.reloc 16, R_X86_64_64, pp_create_T

.section pp_desc_probe,"aw",@progbits
.quad 0
.quad __start_pp_specs_T

# CHECK: pp_specs_T: multiple relocations for specialization record 0 name field
# CHECK: pp_specs_T: relocation offset 16 is outside a pointer-sized specialization field
