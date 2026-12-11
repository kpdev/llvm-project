# This object contributes the first specialization-set input section. The
# marker is intentionally one-past-the-end of this section; it must not be
# mistaken for the first record in the following input section.
.section .rodata,"a",@progbits
.Lfirst_name:
.asciz "first"

.text
.globl pp_create_first
.type pp_create_first,@function
pp_create_first:
  ret

.section pp_specs_T,"a",@progbits
.quad .Lfirst_name
.quad pp_create_first
.globl __pp_marker_one_past_end
__pp_marker_one_past_end:
