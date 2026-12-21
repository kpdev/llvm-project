# REQUIRES: x86, system-linux
# RUN: llvm-mc -filetype=obj -triple=i386-unknown-linux %S/Inputs/pp-table-runtime-interposition-i386-dso.s -o %t.dso.o
# RUN: llvm-mc -filetype=obj -triple=i386-unknown-linux %s -o %t.exe.o
# RUN: mkdir -p %t.dir
# RUN: ld.lld -shared --soname=libpp-table-runtime-i386.so %t.dso.o -o %t.dir/libpp-table-runtime-i386.so
# RUN: ld.lld -pie -E -z now --no-as-needed -rpath '$ORIGIN' --dynamic-linker=/usr/lib32/ld-linux.so.2 %t.exe.o %t.dir/libpp-table-runtime-i386.so -o %t.dir/interpose -e pp_start
# RUN: %t.dir/interpose
# RUN: ld.lld -shared -Bsymbolic --soname=libpp-table-runtime-i386-symbolic.so %t.dso.o -o %t.dir/libpp-table-runtime-i386-symbolic.so
# RUN: ld.lld -pie -E -z now --no-as-needed -rpath '$ORIGIN' --dynamic-linker=/usr/lib32/ld-linux.so.2 %t.exe.o %t.dir/libpp-table-runtime-i386-symbolic.so -o %t.dir/symbolic -e pp_start_symbolic
# RUN: %t.dir/symbolic

# Execute the i386 ELF32 REL dynamic-loader path. The first executable checks
# that a default-visible handler in a DSO's dispatch table is interposed by the
# executable. The -Bsymbolic executable checks that the same table cell instead
# retains the handler defined in its own DSO, validating the R_386_RELATIVE
# addend stored in the PROGBITS table cell.

.text
.globl pp_default_handler
.type pp_default_handler,@function
pp_default_handler:
  retl
.size pp_default_handler, .-pp_default_handler

.globl pp_start
.type pp_start,@function
pp_start:
  calll .Lgetpc_ebx0
.Lgetpc_ebx0:
  popl %ebx
.Ltmp_ebx0:
  addl $_GLOBAL_OFFSET_TABLE_+(.Ltmp_ebx0-.Lgetpc_ebx0), %ebx
  call pp_get_table_cell@PLT
  movl %eax, %esi
  calll .Lgetpc2
.Lgetpc2:
  popl %ecx
.Ltmp2:
  addl $_GLOBAL_OFFSET_TABLE_+(.Ltmp2-.Lgetpc2), %ecx
  movl pp_default_handler@GOT(%ecx), %eax
  cmpl %eax, %esi
  jne .Lfail
  xorl %ebx, %ebx
  movl $1, %eax
  int $0x80
.size pp_start, .-pp_start

.globl pp_start_symbolic
.type pp_start_symbolic,@function
pp_start_symbolic:
  calll .Lgetpc_ebx1
.Lgetpc_ebx1:
  popl %ebx
.Ltmp_ebx1:
  addl $_GLOBAL_OFFSET_TABLE_+(.Ltmp_ebx1-.Lgetpc_ebx1), %ebx
  call pp_get_table_cell@PLT
  movl %eax, %esi
  call pp_get_local_handler@PLT
  cmpl %eax, %esi
  jne .Lfail
  xorl %ebx, %ebx
  movl $1, %eax
  int $0x80
.size pp_start_symbolic, .-pp_start_symbolic

.Lfail:
  movl $1, %ebx
  movl $1, %eax
  int $0x80
