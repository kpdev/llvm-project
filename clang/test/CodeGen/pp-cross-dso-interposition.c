// RUN: mkdir -p %t.dir
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-interposition-owner.c -o %t.dir/libppowner.so
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-interposition-ext.c -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/libppext.so
// RUN: %clang -fPIC -pie -fuse-ld=lld -Wl,-E %S/Inputs/pp-cross-dso-interposition-main.c %S/Inputs/pp-cross-dso-interposition-symbols.s -L%t.dir -lppowner -Wl,--no-as-needed -lppext -Wl,-rpath,%t.dir -o %t.dir/app-interposable
// RUN: %t.dir/app-interposable | FileCheck %s --check-prefix=INTERPOSED
// RUN: %clang -fPIC -shared -fuse-ld=lld -Wl,-Bsymbolic %S/Inputs/pp-cross-dso-interposition-ext.c -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/libppext-symbolic.so
// RUN: %clang -fPIC -pie -fuse-ld=lld -Wl,-E %S/Inputs/pp-cross-dso-interposition-main.c %S/Inputs/pp-cross-dso-interposition-symbols.s -L%t.dir -lppowner -Wl,--no-as-needed -lppext-symbolic -Wl,-rpath,%t.dir -o %t.dir/app-symbolic
// RUN: %t.dir/app-symbolic | FileCheck %s --check-prefix=SYMBOLIC

// A default-visible handler address is preemptible in PIC code and may be
// interposed by the executable. A protected handler stays bound locally.
// Linking the contributor DSO with -Bsymbolic also binds its own default-
// visible handler locally, suppressing executable interposition.

// INTERPOSED: interposed circle
// INTERPOSED-NEXT: extension rectangle
// INTERPOSED-NEXT: default

// SYMBOLIC: extension circle
// SYMBOLIC-NEXT: extension rectangle
// SYMBOLIC-NEXT: default
