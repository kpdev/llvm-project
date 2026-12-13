// RUN: mkdir -p %t.dir
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-owner.c -o %t.dir/libppowner.so
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-extension.c -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/libppextension.so
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-main.c -L%t.dir -lppowner -lppextension -Wl,-rpath,%t.dir -o %t.dir/app
// RUN: %t.dir/app | FileCheck %s

// The default method and Rectangle handler live in libppowner.so.
// libppextension.so contributes Figure.Circle and its handler at startup.
// Dispatch from main must see both DSOs' registrations.

CHECK: circle
CHECK-NEXT: rectangle
CHECK-NEXT: default
