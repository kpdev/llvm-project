// RUN: %clang -fno-pic -no-pie -fuse-ld=lld %s -o %t.out && %t.out | FileCheck %s -check-prefix=CHECK-RT

#include <stdio.h>

struct Circle {};
typedef struct Figure {} < c : Circle > Figure;

struct Decorator {} < Figure; >;

Figure + <decor : Decorator;>;

int main() {

    struct Figure.decor.Figure* f = create_spec(Figure.decor.Figure);
    // CHECK-RT: Tags: 2 1
    printf("Tags: %lld %lld\n",
            f->__pp_specialization_type,
            f->@.__pp_specialization_type);
}
