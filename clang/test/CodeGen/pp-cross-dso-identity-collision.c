// RUN: mkdir -p %t.dir
// RUN: %clang -fPIC -S -emit-llvm %S/Inputs/pp-cross-dso-owner.c -o %t.owner.ll
// RUN: %python %S/Inputs/pp-force-spec-tag-collision.py %t.owner.ll %t.owner.collide.ll
// RUN: %clang -c %t.owner.collide.ll -o %t.owner.o
// RUN: %clang -fPIC -S -emit-llvm %S/Inputs/pp-cross-dso-extension.c -o %t.extension.ll
// RUN: %python %S/Inputs/pp-force-spec-tag-collision.py %t.extension.ll %t.extension.collide.ll
// RUN: %clang -c %t.extension.collide.ll -o %t.extension.o
// RUN: %clang -fPIC -shared -fuse-ld=lld %t.owner.o -o %t.dir/libppowner.so
// RUN: %clang -fPIC -shared -fuse-ld=lld %t.extension.o -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/libppext.so
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-collision-main.c -L%t.dir -lppowner -Wl,--no-as-needed -lppext -Wl,-rpath,%t.dir -o %t.dir/app
// RUN: not --crash %t.dir/app 2>&1 | FileCheck %s

// Synthetically force the distinct Figure.Rectangle and Figure.Circle
// specializations to share one tag. Startup registration must diagnose the
// identity collision using the formal canonical qualified names rather than
// silently accepting either node.

// CHECK: PPC cross-DSO specialization identity collision in Figure: {{(Figure.Rectangle vs Figure.Circle|Figure.Circle vs Figure.Rectangle)}}
