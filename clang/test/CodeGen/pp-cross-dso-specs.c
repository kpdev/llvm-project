// RUN: mkdir -p %t.dir
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-specs-ext.c -o %t.dir/libppspec.so
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-specs-main.c -L%t.dir -lppspec -Wl,-rpath,%t.dir -o %t.dir/app
// RUN: %t.dir/app | FileCheck %s
// RUN: %clang -fPIC -shared -fuse-ld=lld -Wl,-Bsymbolic %S/Inputs/pp-cross-dso-specs-ext.c -o %t.dir/libppspec-symbolic.so
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-specs-main.c -L%t.dir -lppspec-symbolic -Wl,-rpath,%t.dir -o %t.dir/app-symbolic
// RUN: %t.dir/app-symbolic | FileCheck %s

// Specializations contributed by the executable (Triangle and the header's
// Rectangle/base) and by a contributor DSO (Circle) must form one deduplicated
// process-wide enumeration visible from both sides. Entries are ordered by
// stable specialization tag, independent of registration/load order. The
// same holds when the contributor DSO is linked with -Bsymbolic.

// CHECK: count=4 ext_count=4
// CHECK-NEXT: sorted=1 extmatch=1 seen=1111
// CHECK-NEXT: oob=1 neg=1
