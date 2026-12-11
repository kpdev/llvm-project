# RUN: llvm-mc -filetype=obj -triple=x86_64-unknown-linux %s -o %t.o
# RUN: not ld.lld %t.o -o %t 2>&1 | FileCheck %s

.section pp_desc_bad,"a",@progbits
.byte 0

.section pp_impl_orphan,"a",@progbits
.byte 0

# CHECK: size 1 is not a whole number of pointer-sized descriptor fields
# CHECK: PPC implementation section has no pp_desc_orphan descriptor
