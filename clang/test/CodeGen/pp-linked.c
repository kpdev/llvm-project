
// RUN: %clang -fno-pic -no-pie -fuse-ld=lld -c %S/Inputs/Figure.c -o %t.f.o
// RUN: %clang -fno-pic -no-pie -fuse-ld=lld -c %S/Inputs/Triangle.c -o %t.t.o
// RUN: %clang -fno-pic -no-pie -fuse-ld=lld -c %s -o %t.a.o
// RUN: %clang -no-pie -fuse-ld=lld %t.f.o %t.t.o %t.a.o -o %t.out
// RUN: %t.out | FileCheck %s -check-prefix=CHECK-RT

// Build a real PIC shared object from three translation units, then exercise
// its dispatch table from a separate executable.
// RUN: mkdir -p %t.dir
// RUN: %clang -fPIC -c %S/Inputs/Figure.c -o %t.dir/Figure.o
// RUN: %clang -fPIC -c %S/Inputs/Triangle.c -o %t.dir/Triangle.o
// RUN: %clang -fPIC -c %s -o %t.dir/pp-linked.o
// RUN: %clang -shared -fuse-ld=lld -Wl,-z,relro %t.dir/Figure.o %t.dir/Triangle.o %t.dir/pp-linked.o -o %t.dir/libpppic.so
// RUN: %clang -fPIE -pie -fuse-ld=lld %S/Inputs/pp-pic-driver.c -L%t.dir -lpppic -Wl,-rpath,%t.dir -o %t.pic.out
// RUN: %t.pic.out | FileCheck %s --check-prefix=CHECK-PIC
// RUN: llvm-readobj --sections --relocations %t.dir/libpppic.so | FileCheck %s --check-prefix=CHECK-PIC-ELF
// RUN: llvm-readobj --sections --relocations %t.pic.out | FileCheck %s --check-prefix=CHECK-PIE-ELF
// RUN: llvm-readobj --dynamic-table %t.dir/libpppic.so | FileCheck %s --check-prefix=CHECK-PIC-DYNAMIC
// RUN: llvm-readobj --elf-output-style=GNU --program-headers --section-mapping %t.dir/libpppic.so | %python %S/Inputs/check-pp-pic-relro.py

#include "Inputs/pp-linked-figure.h"
#include "Inputs/pp-linked-triangle.h"
#include <stdio.h>

void test_create_spec_linkage_from_diff_compilation_units() {
    struct Figure.Circle* fc = create_spec(Figure.Circle);
}

typedef struct Rhombus { int a, b; } Rhombus;
// Check version without struct key word
Figure + < Rhombus; >;

void PrintFigure<Figure.Rhombus *p>() {
    struct Figure.Rhombus r = *p;
    printf(">>> Rhombus: color = %d, a = %d, b = %d\n",
            r.color, r.@a, r.@b);
}

void PrintFigureWithArg<struct Figure* f>(int i)
{
    printf(">>> PrintFigureWithArg Default Color = %d, Param = %d\n",
        f->color,
        i);
}

void PrintFigureWithArg<struct Figure.Rhombus *p>(int i)
{
    struct Figure.Rhombus r = *p;
    printf(">>> PrintFigureWithArg Rhombus Color = %d, \
            a = %d, b = %d, Param = %d\n",
        r.color,
        r.@a,
        r.@b,
        i);
}


struct Simple {} < >;

struct Decorator {
} < struct Simple; >;

struct Simple + < struct Decorator;> ;
struct Simple + < struct Circle;> ;

// Called by the executable-side driver after this file is linked into a DSO.
void pp_pic_run_dispatch(void) {
    struct Figure.Circle fc;
    PrintFigure<&fc>();

    struct Figure.Triangle ft;
    ft.color = 123;
    ft.@a = 1;
    ft.@b = 2;
    ft.@c = 3;
    PrintFigure<&ft>();
}

int main()
{
    struct Simple.Decorator.Simple.Circle sd;
    // CHECK-RT: [1 1 2]
    printf("[%lld %lld %lld]\n",
        sd.__pp_specialization_type,
        sd.@.__pp_specialization_type,
        sd.@.@.__pp_specialization_type
    );

    sd.@.@.@r = 0;
    struct Simple* s_ptr = create_spec(Simple.Decorator.Simple.Circle);

    // PP-EXT TODO: Make it work
    // // C~HECK-RT: [1 1 2]
    // printf("[%d %d %d]\n",
    //     s_ptr->__pp_specialization_type,
    //     s_ptr->@.__pp_specialization_type,
    //     s_ptr->@.@.__pp_specialization_type
    // );

    // CHECK-RT: FigCircle: 42 4294967295
    // CHECK-RT-NEXT: Circle tags check: [1]
    printCircle();
    // CHECK-RT-NEXT: FigRect: 5 7 255
    // CHECK-RT-NEXT: Rectangle tags check: [1]
    printRectangle();
    // CHECK-RT-NEXT: FigTriangle: 1 2 3 1
    // CHECK-RT-NEXT: Triangle tags check: [1]
    printTriangle();

    struct Figure.Circle fc;
    fc.color = 111;
    fc.@r = 100;

    // CHECK-RT: PrintFigure Default body
    PrintFigure<&fc>();

    // CHECK-RT: >>> Triangle: color = 555, a = 10, b = 20, c = 30
    struct Figure.Triangle ft;
    ft.color = 555;
    ft.@a = 10;
    ft.@b = 20;
    ft.@c = 30;
    PrintFigure<&ft>();


    // CHECK-RT: >>> Rectangle: color = 333, w = 22, h = 11
    struct Figure.Rectangle fr;
    fr.color = 333;
    fr.@w = 22;
    fr.@h = 11;
    PrintFigure<&fr>();

    // CHECK-RT: >>> Rhombus: color = 999, a = 10000, b = 20000
    struct Figure.Rhombus frh;
    frh.color = 999;
    frh.@a = 10000;
    frh.@b = 20000;
    PrintFigure<&frh>();

    // CHECK-RT: >>> PrintFigureWithArg Default Color = 333, Param = 111
    PrintFigureWithArg<&fr>(111);

    // CHECK-RT: >>> PrintFigureWithArg Rhombus Color = 999, a = 10000, b = 20000, Param = 42
    PrintFigureWithArg<&frh>(42);

    // CHECK-RT: >>> PrintFigureWithArg Rhombus
    struct Figure* Ptr = create_spec(Figure.Rhombus);
    PrintFigureWithArg<Ptr>(42);

    // Test access to tail part
    struct Figure.Circle f_test;
    struct Circle cc1 = f_test.@;
    f_test.@ = cc1;
    struct Circle* ptr_cc1 = &(f_test.@);
    ptr_cc1->r = 66;

    struct Figure.Circle* f_ptr = &f_test;
    struct Circle cc2 = f_ptr->@;
    struct Circle* ptr_cc2 = &(f_ptr->@);
    ptr_cc2->r = 55;

    return 0;
}

// CHECK-PIC: PrintFigure Default body
// CHECK-PIC-NEXT: >>> Triangle: color = 123, a = 1, b = 2, c = 3
// CHECK-PIC-NEXT: PIE global tag: {{[1-9][0-9]*}}
// CHECK-PIC-ELF: Name: pp_table_PrintFigure
// CHECK-PIC-ELF: Type: SHT_NOBITS
// CHECK-PIC-ELF: R_X86_64_RELATIVE
// CHECK-PIC-ELF: R_X86_64_64
// CHECK-PIC-DYNAMIC: DynamicSection
// CHECK-PIC-DYNAMIC-NOT: TEXTREL
// CHECK-PIE-ELF: Name: pp_table_PPGlobalProbe
// CHECK-PIE-ELF: Type: SHT_NOBITS
// CHECK-PIE-ELF: R_X86_64_RELATIVE
