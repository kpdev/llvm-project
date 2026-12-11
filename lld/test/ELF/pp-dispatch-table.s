# REQUIRES: x86
# RUN: llvm-mc -filetype=obj -triple=x86_64 %s -o %t.o
# RUN: ld.lld %t.o -o %t
# RUN: llvm-readelf -SW %t | FileCheck %s --check-prefix=READONLY
# RUN: not ld.lld %t.o --defsym=__start_pp_table_Pick=0 -o %t.bad 2>&1 | FileCheck %s --check-prefix=START
# RUN: not ld.lld %t.o --defsym=__stop_pp_specs_A=0 -o %t.bad 2>&1 | FileCheck %s --check-prefix=SPAN
# RUN: llvm-mc -filetype=obj -triple=x86_64 --defsym=BAD_ZERO=1 %s -o %t.zero.o
# RUN: not ld.lld %t.zero.o -o %t.bad 2>&1 | FileCheck %s --check-prefix=ZERO
# RUN: llvm-mc -filetype=obj -triple=x86_64 --defsym=DUP_DESC=1 %s -o %t.dup.o
# RUN: not ld.lld %t.dup.o -o %t.bad 2>&1 | FileCheck %s --check-prefix=DUP
# RUN: llvm-mc -filetype=obj -triple=x86_64 --defsym=WRITABLE=1 %s -o %t.write.o
# RUN: not ld.lld %t.write.o -o %t.bad 2>&1 | FileCheck %s --check-prefix=WRITE
# RUN: llvm-mc -filetype=obj -triple=x86_64 --defsym=BAD_TAG=1 %s -o %t.tag.o
# RUN: not ld.lld %t.tag.o -o %t.bad 2>&1 | FileCheck %s --check-prefix=TAG

# READONLY: pp_table_Pick PROGBITS {{[0-9a-f]+}} {{[0-9a-f]+}} 000010 00 A 0 0 8
# START: error: pp_table_Pick: invalid PP table start symbol __start_pp_table_Pick
# SPAN: error: pp_table_Pick: invalid PP specialization section span for __start_pp_specs_A
# ZERO: error: pp_table_Pick: void specialization must have tag zero
# DUP: error: {{.*}}: duplicate PPC descriptor for Pick
# WRITE: error: pp_table_Pick: PP table must be read-only
# TAG: error: pp_table_Pick: __pp_tagval___pp_struct_A__rect must be an absolute PP tag

.text
.globl _start
_start:
  ret
handler:
  ret

.section .rodata,"a",@progbits
.Lvoid:
  .asciz "void"
.Lrect:
  .asciz "rect"

.section pp_specs_A,"a",@progbits
.macro void_record
  .globl __pp_marker___pp_struct_A
__pp_marker___pp_struct_A:
  .quad .Lvoid, 0
.endm
.ifndef BAD_ZERO
  void_record
.endif
.globl __pp_marker___pp_struct_A__rect
__pp_marker___pp_struct_A__rect:
  .quad .Lrect, 0
.ifdef BAD_ZERO
  void_record
.endif

.section pp_desc_Pick,"a",@progbits
  .quad handler, __start_pp_specs_A
.ifdef DUP_DESC
.section pp_desc_Pick,"a",@progbits,unique,1
  .quad handler, __start_pp_specs_A
.endif

.section pp_impl_Pick,"a",@progbits
  .quad handler, __pp_marker___pp_struct_A__rect

.section .data,"aw",@progbits
  .quad __start_pp_table_Pick, __stop_pp_specs_A

.ifdef WRITABLE
.section pp_table_Pick,"aw",@progbits
  .quad 0
.endif

.ifdef BAD_TAG
.globl __pp_tagval___pp_struct_A__rect
.set __pp_tagval___pp_struct_A__rect, .Lvoid + 1
.endif
