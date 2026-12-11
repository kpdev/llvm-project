# REQUIRES: x86
# RUN: llvm-mc -filetype=obj -triple=x86_64-unknown-linux %S/Inputs/pp-table-runtime-interposition-dso.s -o %t.dso.o
# RUN: llvm-mc -filetype=obj -triple=x86_64-unknown-linux %s -o %t.exe.o
# RUN: mkdir -p %t.dir
# RUN: ld.lld -shared --soname=libpp-table-runtime.so %t.dso.o -o %t.dir/libpp-table-runtime.so
# RUN: ld.lld -pie -E -z now --no-as-needed -rpath '$ORIGIN' --dynamic-linker=/lib64/ld-linux-x86-64.so.2 %t.exe.o %t.dir/libpp-table-runtime.so -o %t.dir/interpose -e pp_start
# RUN: %t.dir/interpose
# RUN: ld.lld -shared -Bsymbolic --soname=libpp-table-runtime-symbolic.so %t.dso.o -o %t.dir/libpp-table-runtime-symbolic.so
# RUN: ld.lld -pie -E -z now --no-as-needed -rpath '$ORIGIN' --dynamic-linker=/lib64/ld-linux-x86-64.so.2 %t.exe.o %t.dir/libpp-table-runtime-symbolic.so -o %t.dir/symbolic -e pp_start_symbolic
# RUN: %t.dir/symbolic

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
  jne .Lfail
  xorl %edi, %edi
  jmp .Lexit
.size pp_start, .-pp_start

.globl pp_start_symbolic
.type pp_start_symbolic,@function
pp_start_symbolic:
  call pp_get_table_cell@PLT
  movq %rax, %rbx
  call pp_get_local_handler@PLT
  cmpq %rax, %rbx
  jne .Lfail
  xorl %edi, %edi
  jmp .Lexit
.size pp_start_symbolic, .-pp_start_symbolic

.Lfail:
  movl $1, %edi
.Lexit:
  movl $60, %eax
  syscall
