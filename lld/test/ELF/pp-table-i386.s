# REQUIRES: x86
# RUN: llvm-mc -filetype=obj -triple=i386-unknown-linux %s -o %t.o
# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-readobj -S -r %t.so | FileCheck %s
# RUN: ld.lld %t.o -o %t.exe -e pp_hidden_handler
# RUN: llvm-readobj -x pp_table_probe %t.exe | FileCheck %s --check-prefix=NONPIC

# i386 uses ELF32 REL dynamic relocations, whose addends live in the relocated
# table cells. A preemptible handler uses R_386_32, while a hidden handler is
# bound locally and uses R_386_RELATIVE with the cell initialized to the
# handler's link-time address.

.text
.globl pp_hidden_handler
.hidden pp_hidden_handler
.type pp_hidden_handler,@function
pp_hidden_handler:
  retl
.size pp_hidden_handler, .-pp_hidden_handler

.globl pp_default_handler
.type pp_default_handler,@function
pp_default_handler:
  retl
.size pp_default_handler, .-pp_default_handler

.globl pp_create_hidden
.type pp_create_hidden,@function
pp_create_hidden:
  retl
.size pp_create_hidden, .-pp_create_hidden

.globl pp_create_default
.type pp_create_default,@function
pp_create_default:
  retl
.size pp_create_default, .-pp_create_default

.section .rodata,"a",@progbits
.Lhidden_name:
  .asciz "hidden"
.Ldefault_name:
  .asciz "default"

.section pp_specs_T,"aw",@progbits
.globl __pp_marker_hidden
__pp_marker_hidden:
  .long .Lhidden_name
  .long pp_create_hidden

.globl __pp_marker_default
__pp_marker_default:
  .long .Ldefault_name
  .long pp_create_default

.section pp_desc_probe,"aw",@progbits
  .long 0
  .long __start_pp_specs_T

.section pp_impl_probe,"aw",@progbits
  .long pp_hidden_handler
  .long __pp_marker_hidden
  .long pp_default_handler
  .long __pp_marker_default

# CHECK: Name: pp_table_probe
# CHECK: Type: SHT_PROGBITS
# CHECK: .rel.dyn {
# CHECK: R_386_RELATIVE
# CHECK: R_386_32 pp_default_handler
# CHECK: }

# NONPIC-LABEL: Hex dump of section 'pp_table_probe':
# NONPIC-NEXT: 0x{{[0-9a-fA-F]+}} {{[0-9a-fA-F]*[1-9a-fA-F][0-9a-fA-F]*}} {{[0-9a-fA-F]*[1-9a-fA-F][0-9a-fA-F]*}}
