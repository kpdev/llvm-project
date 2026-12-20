// RUN: mkdir -p %t.dir
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-owner.c -o %t.dir/libppowner.so
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-extension.c -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/libppext1.so
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-extension.c -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/libppext2.so
// RUN: %clang -fPIC -pie -fuse-ld=lld %S/Inputs/pp-cross-dso-main.c -L%t.dir -lppowner -Wl,--no-as-needed -lppext1 -lppext2 -Wl,-rpath,%t.dir -o %t.dir/app
// RUN: not --crash %t.dir/app 2>&1 | FileCheck %s

// Two independently linked contributor DSOs register the same specialization
// tuple (Figure.Circle) for VisitFigure. Startup registration must detect the
// duplicate and terminate instead of depending on load order.

// CHECK: PPC duplicate cross-DSO handler registration for __pp_mm_1_VisitFigure
