.text
.globl _start
.type _start,@function
_start:
  xorl %ebp, %ebp
  andl $-16, %esp
  calll main
  movl %eax, %ebx
  movl $1, %eax
  int $0x80
.size _start, .-_start
