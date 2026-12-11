# RUN: llvm-mc -filetype=obj -triple=x86_64-unknown-linux %s -o %t.o
# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-readobj --relocations %t.so | FileCheck %s --check-prefix=CHECK-INTERPOSABLE
# RUN: ld.lld -shared -Bsymbolic %t.o -o %t.symbolic.so
# RUN: llvm-readobj --relocations %t.symbolic.so | FileCheck %s --check-prefix=CHECK-SYMBOLIC
# RUN: llvm-mc -filetype=obj -triple=x86_64-unknown-linux %S/Inputs/pp-table-symbol-interposition-override.s -o %t.override.o
# RUN: ld.lld -pie -E %t.override.o %t.so -o %t.exe -e pp_start
# RUN: llvm-readobj --dyn-symbols %t.exe | FileCheck %s --check-prefix=CHECK-EXE

# Default-visible handlers in a DSO are interposable and therefore need
# symbol-based dynamic relocations. Hidden and protected handlers are bound
# locally. -Bsymbolic also binds default-visible definitions locally.
#
# The final link additionally checks that an executable definition of the
# default-visible handler is exported for the DSO's dynamic lookup.

.text
.globl pp_hidden_handler
.hidden pp_hidden_handler
.type pp_hidden_handler,@function
pp_hidden_handler:
  ret
.size pp_hidden_handler, .-pp_hidden_handler

.globl pp_protected_handler
.protected pp_protected_handler
.type pp_protected_handler,@function
pp_protected_handler:
  ret
.size pp_protected_handler, .-pp_protected_handler

.globl pp_default_handler
.type pp_default_handler,@function
pp_default_handler:
  ret
.size pp_default_handler, .-pp_default_handler

.globl pp_create_hidden
.type pp_create_hidden,@function
pp_create_hidden:
  ret
.size pp_create_hidden, .-pp_create_hidden

.globl pp_create_protected
.type pp_create_protected,@function
pp_create_protected:
  ret
.size pp_create_protected, .-pp_create_protected

.globl pp_create_default
.type pp_create_default,@function
pp_create_default:
  ret
.size pp_create_default, .-pp_create_default

.section .rodata,"a",@progbits
.Lhidden_name:
.asciz "hidden"
.Lprotected_name:
.asciz "protected"
.Ldefault_name:
.asciz "default"

.section pp_specs_T,"aw",@progbits
.globl __pp_marker_hidden
__pp_marker_hidden:
.quad .Lhidden_name
.quad pp_create_hidden

.globl __pp_marker_protected
__pp_marker_protected:
.quad .Lprotected_name
.quad pp_create_protected

.globl __pp_marker_default
__pp_marker_default:
.quad .Ldefault_name
.quad pp_create_default

.section pp_desc_probe,"aw",@progbits
.quad 0
.quad __start_pp_specs_T

.section pp_impl_probe,"aw",@progbits
.quad pp_hidden_handler
.quad __pp_marker_hidden
.quad pp_protected_handler
.quad __pp_marker_protected
.quad pp_default_handler
.quad __pp_marker_default

# CHECK-INTERPOSABLE: Section ({{.*}}) .rela.dyn {
# CHECK-INTERPOSABLE: R_X86_64_RELATIVE
# CHECK-INTERPOSABLE: R_X86_64_RELATIVE
# CHECK-INTERPOSABLE: R_X86_64_64 pp_default_handler
# CHECK-INTERPOSABLE-NOT: R_X86_64_64 pp_hidden_handler
# CHECK-INTERPOSABLE-NOT: R_X86_64_64 pp_protected_handler

# CHECK-SYMBOLIC: Section ({{.*}}) .rela.dyn {
# CHECK-SYMBOLIC-COUNT-3: R_X86_64_RELATIVE
# CHECK-SYMBOLIC-NOT: R_X86_64_64 pp_default_handler
# CHECK-SYMBOLIC-NOT: R_X86_64_64 pp_hidden_handler
# CHECK-SYMBOLIC-NOT: R_X86_64_64 pp_protected_handler

# CHECK-EXE: Name: pp_default_handler
