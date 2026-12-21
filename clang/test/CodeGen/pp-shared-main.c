// RUN: %clang -fno-pic -no-pie -fuse-ld=lld %S/Inputs/pp-shared-lib.c %s -o %t.out
// RUN: %t.out | FileCheck %s -check-prefix=CHECK-RT

#include <stdio.h>

int mylib_s1_tag(void);
int mylib_s2_tag(void);
int mylib_spec_count(void);

struct Figure{}<>;
struct S3{};
struct Figure + <struct S3;>;

int main(void) {
    // The tag numbering and specialization list must be consistent across TUs.
    // CHECK-RT: [Lib] S1 tag: 1
    // CHECK-RT-NEXT: [Lib] S2 tag: 2
    // CHECK-RT-NEXT: [Main] S3 tag: 3
    // CHECK-RT-NEXT: [Lib] specialization count: 4
    // CHECK-RT-NEXT: [Main] specialization count: 4
    printf("[Lib] S1 tag: %d\n", mylib_s1_tag());
    printf("[Lib] S2 tag: %d\n", mylib_s2_tag());
    struct Figure.S3 s3;
    printf("[Main] S3 tag: %lld\n", s3.__pp_specialization_type);
    printf("[Lib] specialization count: %d\n", mylib_spec_count());
    printf("[Main] specialization count: %d\n", get_spec_size(Figure));
    return 0;
}
