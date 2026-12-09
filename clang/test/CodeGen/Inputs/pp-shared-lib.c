#include "pp-linked-figure.h"
#include <stdio.h>

struct S1{};
struct S2{};

struct Figure + <struct S1;>;
struct Figure + <struct S2;>;

int mylib_s1_tag(void) {
    struct Figure.S1 value;
    return value.__pp_specialization_type;
}

int mylib_s2_tag(void) {
    struct Figure.S2 value;
    return value.__pp_specialization_type;
}

int mylib_spec_count(void) {
    return get_spec_size(Figure);
}
