// RUN: mkdir -p %t.dir
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-3dso-owner.c -o %t.dir/libppowner.so
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-3dso-circle.c -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/libppcircle.so
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-3dso-triangle.c -L%t.dir -Wl,--no-as-needed -lppcircle -lppowner -Wl,-rpath,%t.dir -o %t.dir/libpptriangle.so
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-3dso-main.c -L%t.dir -Wl,--no-as-needed -lppowner -lppcircle -lpptriangle -Wl,-rpath,%t.dir -o %t.dir/app-owner-circle-triangle
// RUN: %t.dir/app-owner-circle-triangle | FileCheck %s
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-3dso-main.c -L%t.dir -Wl,--no-as-needed -lppowner -lpptriangle -lppcircle -Wl,-rpath,%t.dir -o %t.dir/app-owner-triangle-circle
// RUN: %t.dir/app-owner-triangle-circle | FileCheck %s
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-3dso-main.c -L%t.dir -Wl,--no-as-needed -lppowner -lpptriangle -Wl,-rpath,%t.dir -o %t.dir/app-transitive
// RUN: %t.dir/app-transitive | FileCheck %s

// Three startup-loaded DSOs: the owner provides the default handler and
// Rectangle, libppcircle contributes Circle, and libpptriangle contributes
// Triangle. libpptriangle has a retained (--no-as-needed) dependency on
// libppcircle, so app-transitive loads libppcircle only transitively from the
// executable's link. All direct link-order permutations and the transitive
// arrangement must dispatch identically.

// CHECK: circle
// CHECK-NEXT: rectangle
// CHECK-NEXT: triangle
// CHECK-NEXT: default
