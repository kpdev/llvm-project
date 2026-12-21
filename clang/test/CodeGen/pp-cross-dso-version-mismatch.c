// RUN: mkdir -p %t.dir
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-abi-owner.c -o %t.dir/libppowner.so
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-abi-version-main.c -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/app
// RUN: not --crash %t.dir/app 2>&1 | FileCheck %s

// A metadata producer using a stale ABI version must be diagnosed explicitly
// by the owner-side registration entry point.

// CHECK: PPC cross-DSO metadata ABI version mismatch for __pp_mm_1_VisitFigure
