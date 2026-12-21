// RUN: mkdir -p %t.dir
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-mm-owner.c -o %t.dir/libppowner.so
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-mm-ext-a.c -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/libppexta.so
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-mm-ext-b.c -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/libppextb.so
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-mm-main.c -L%t.dir -lppowner -Wl,--no-as-needed -lppexta -lppextb -Wl,-rpath,%t.dir -o %t.dir/app-ab
// RUN: %t.dir/app-ab | FileCheck %s
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-mm-main.c -L%t.dir -lppowner -Wl,--no-as-needed -lppextb -lppexta -Wl,-rpath,%t.dir -o %t.dir/app-ba
// RUN: %t.dir/app-ba | FileCheck %s

// Two-axis dispatch where the owner DSO provides the default handler and two
// contributor DSOs provide disjoint subsets of the specialization tuples.
// Linking the contributors in opposite orders must produce the same result.

// CHECK: circle-circle
// CHECK-NEXT: circle-rectangle
// CHECK-NEXT: rectangle-circle
// CHECK-NEXT: rectangle-rectangle
// CHECK-NEXT: default
// CHECK-NEXT: default
