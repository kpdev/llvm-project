// RUN: mkdir -p %t.dir
// RUN: %clang --target=i386-unknown-linux-gnu -ffreestanding -fno-builtin -fPIC -c %S/Inputs/pp-cross-dso-i386-owner.c -o %t.owner.o
// RUN: %clang --target=i386-unknown-linux-gnu -ffreestanding -fno-builtin -fPIC -c %S/Inputs/pp-cross-dso-i386-extension.c -o %t.extension.o
// RUN: %clang --target=i386-unknown-linux-gnu -ffreestanding -fno-builtin -fPIC -c %S/Inputs/pp-cross-dso-i386-main.c -o %t.main.o
// RUN: %clang --target=i386-unknown-linux-gnu -c %S/Inputs/pp-cross-dso-i386-start.s -o %t.start.o
// RUN: %clang --target=i386-unknown-linux-gnu -fuse-ld=lld -nostdlib -shared -Wl,-soname,libppowner-i386.so %t.owner.o -o %t.dir/libppowner-i386.so
// RUN: %clang --target=i386-unknown-linux-gnu -fuse-ld=lld -nostdlib -shared -Wl,-soname,libppextension-i386.so %t.extension.o -L%t.dir -lppowner-i386 -Wl,-rpath,%t.dir -o %t.dir/libppextension-i386.so
// RUN: %clang --target=i386-unknown-linux-gnu -fuse-ld=lld -nostdlib -pie -Wl,--export-dynamic -Wl,--dynamic-linker=/usr/lib32/ld-linux.so.2 -Wl,-e,_start -Wl,-rpath,%t.dir %t.main.o %t.start.o -L%t.dir -Wl,--no-as-needed -lppowner-i386 -lppextension-i386 -o %t.dir/app
// RUN: %t.dir/app

// End-to-end 32-bit ELF cross-DSO PIC dispatch, registry enumeration, and
// 64-bit tag handling using a freestanding i386 executable and DSOs. This
// requires the i386 dynamic loader from libc6-i386 (no 32-bit libc is needed).
