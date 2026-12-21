// RUN: mkdir -p %t.dir
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-abi-owner.c -o %t.dir/libppowner.so
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-abi-bad-extension.c -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/libppext.so
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-abi-main.c -L%t.dir -lppowner -Wl,--no-as-needed -lppext -Wl,-rpath,%t.dir -o %t.dir/app
// RUN: not --crash %t.dir/app 2>&1 | FileCheck %s

// The contributor DSO defines Figure.Circle with a different layout. Startup
// specialization registration must reject the ABI mismatch instead of silently
// reusing whichever create_spec happened to register first.

// CHECK: PPC cross-DSO specialization layout mismatch for __pp_struct_Figure__Circle in Figure
