// RUN: %clang -O1 -Xclang -disable-llvm-passes -S -emit-llvm %s -o - | FileCheck %s --check-prefix=RAW
// RUN: %clang -O1 -Xclang -disable-llvm-passes -S -emit-llvm %s -o - | FileCheck %s --check-prefix=TAG
// RUN: %clang -O2 -fuse-ld=lld -no-pie %s -o %t && %t
// RUN: %clang -O2 -fuse-ld=lld -no-pie -mllvm -pp-guarded-dispatch=false -mllvm -pp-forward-tags=false %s -o %t.off && %t.off

#include <stdlib.h>

typedef struct Payload { int value; } Payload;
typedef struct Family { int common; } case {
  first: Payload;
  second: Payload;
} Family;

int Select<Family *a, Family *b>() { return -1; }
int Select<Family.first *a, Family.second *b>() { return 12; }
int Select<Family.second *a, Family.second *b>() { return 22; }

// CodeGen preserves the dispatch boundary and marks a partially concrete tuple.
// RAW-LABEL: define{{.*}} i32 @local(
// RAW: %pp_head = getelementptr inbounds %struct.__pp_struct_Family__first, ptr %a, i32 0, i32 0
// RAW: %pp_spec_type = getelementptr inbounds %struct.Family, ptr %pp_head, i32 0, i32 1
// RAW: call i32 @__pp_mm_2_Select({{.*}}!pp.call.candidate ![[PARTIAL:[0-9]+]]
int local(Family *dynamic) {
  Family.first a;
  a.first.value = 1;
  return Select<&a, dynamic>();
}

static volatile int observed;
int chain(Family *dynamic, int take) {
  Family.first a;
  if (!take)
    return 0;
  observed = take;
  return Select<&a, dynamic>();
}

__attribute__((noinline)) void mutate(Family *p, int change) {
  if (change)
    init_spec(Family.second, p);
}

int clobbered(Family *dynamic) {
  Family.first a;
  mutate(&a, 1);
  return Select<&a, dynamic>();
}

int joined(Family *dynamic, int change) {
  Family.first a;
  if (change)
    init_spec(Family.second, &a);
  return Select<&a, dynamic>();
}

int pointer_only(Family.first *p, Family *dynamic) {
  return Select<p, dynamic>();
}

int main(void) {
  Family.second b;
  if (local(&b) != 12 || chain(&b, 1) != 12 || chain(&b, 0) != 0)
    abort();
  if (clobbered(&b) != 22 || joined(&b, 0) != 12 || joined(&b, 1) != 22)
    abort();
  Family.first a;
  init_spec(Family.second, &a);
  if (pointer_only(&a, &b) != 22)
    abort();
  return 0;
}

// RAW: ![[PARTIAL]] = !{!""}
// TAG: load i32, ptr {{.*}}, align 4, !pp.dispatch.tag ![[TAG:[0-9]+]]
// TAG: ![[TAG]] = !{}
