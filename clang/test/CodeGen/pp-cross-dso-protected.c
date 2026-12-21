// RUN: mkdir -p %t.dir
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-protected-owner.c -o %t.dir/libppowner.so
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-protected-extension.c -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/libppext.so
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-protected-main.c -L%t.dir -lppowner -Wl,--no-as-needed -lppext -Wl,-rpath,%t.dir -o %t.dir/app
// RUN: %t.dir/app | FileCheck %s

// A protected owner default method keeps its exported, non-preemptible
// visibility for the registry API, so a contributor DSO can still register a
// handler for it across ELF visibility boundaries.

// CHECK: circle
// CHECK-NEXT: protected-default
