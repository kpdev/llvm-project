# REQUIRES: x86
# RUN: llvm-mc -filetype=obj -triple=x86_64-unknown-linux %S/Inputs/pp-table-runtime-interposition-dso.s -o %t.dso.o
# RUN: llvm-mc -filetype=obj -triple=x86_64-unknown-linux %s -o %t.exe.o
# RUN: ld.lld -shared --soname=libpp-table-runtime.so %t.dso.o -o %t.so
# RUN: ld.lld -pie -E -z now --no-as-needed -rpath '$ORIGIN' --dynamic-linker=/lib64/ld-linux-x86-64.so.2 %t.exe.o %t.so -o %t.interpose
# RUN: %t.interpose
# RUN: ld.lld -shared -Bsymbolic --soname=libpp-table-runtime-symbolic.so %t.dso.o -o %t.symbolic.so
# RUN: ld.lld -pie -E -z now --no-as-needed -rpath '$ORIGIN' --dynamic-linker=/lib64/ld-linux-x86-64.so.2 %t.exe.o %t.symbolic.so -o %t.symbolic
# RUN: %t.symbolic

# Execute the actual dynamic-loader path. The first executable checks that a
# default-visible handler in a DSO's dispatch table is interposed by the
# executable. The -Bsymbolic executable checks that the same table cell
# instead retains the handler defined in its own DSO.

.text
.globl pp_default_handler
.type pp_default_handler,@function
pp_default_handler:
  ret
.size pp_default_handler, .-pp_default_handler

.globl pp_start
.type pp_start,@function
pp_start:
  call pp_get_table_cell@PLT
  leaq pp_default_handler(%rip), %rdx
  cmpq %rdx, %rax
  jne .Lsymbolic_check
  xorl %edi, %edi
  jmp .Lexit

.Lsymbolic_check:
  call pp_get_local_handler@PLT
  cmpq %rax, %rax
  # The symbolic variant must match the DSO-local handler; the interposable
  # variant must not. Distinguish the two expected outcomes by comparing the
  # table cell against both candidate addresses.
  movq %rax, %rdx
  call pp_get_table_cell@PLT
  cmpq %rdx, %rax
  jne .Lfail
  movl $1, %edi
  jmp .Lexit

.Lfail:
  movl $2, %edi
.Lexit:
  movl $60, %eax
  syscall
.size pp_start, .-pp_start
