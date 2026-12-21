// RUN: mkdir -p %t.dir
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-sig-owner.c -o %t.dir/libppowner.so
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-sig-extension.c -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/libppext.so
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-sig-main.c -L%t.dir -lppowner -Wl,--no-as-needed -lppext -Wl,-rpath,%t.dir -o %t.dir/app
// RUN: not --crash %t.dir/app 2>&1 | FileCheck %s

// The contributor specializes the same multimethod name/arity but with an
// incompatible non-dispatch parameter type (long long instead of int). Startup
// registration must diagnose the method signature mismatch.

// CHECK: PPC cross-DSO method signature mismatch for __pp_mm_1_VisitFigure
