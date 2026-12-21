// Executable-side interposers for the default-visible and protected handler
// symbols defined by the contributor DSO. Linking the executable with
// --export-dynamic exposes both definitions to dynamic symbol resolution.

.text
.globl __pp_mm_1_VisitFigure__pp_struct_Figure__Circle__pp_spec
.type __pp_mm_1_VisitFigure__pp_struct_Figure__Circle__pp_spec,@function
__pp_mm_1_VisitFigure__pp_struct_Figure__Circle__pp_spec:
  lea .Linterposed_circle(%rip), %rdi
  jmp puts@PLT
.size __pp_mm_1_VisitFigure__pp_struct_Figure__Circle__pp_spec, .-__pp_mm_1_VisitFigure__pp_struct_Figure__Circle__pp_spec

.globl __pp_mm_1_VisitFigure__pp_struct_Figure__Rectangle__pp_spec
.type __pp_mm_1_VisitFigure__pp_struct_Figure__Rectangle__pp_spec,@function
__pp_mm_1_VisitFigure__pp_struct_Figure__Rectangle__pp_spec:
  lea .Linterposed_rectangle(%rip), %rdi
  jmp puts@PLT
.size __pp_mm_1_VisitFigure__pp_struct_Figure__Rectangle__pp_spec, .-__pp_mm_1_VisitFigure__pp_struct_Figure__Rectangle__pp_spec

.section .rodata
.Linterposed_circle:
  .asciz "interposed circle"
.Linterposed_rectangle:
  .asciz "interposed rectangle"

.section .note.GNU-stack,"",@progbits
