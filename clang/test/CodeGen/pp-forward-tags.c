// RUN: %clang -O1 -mllvm -pp-guarded-dispatch=false -Xclang -disable-llvm-passes -S -emit-llvm %s -o - | FileCheck %s --check-prefix=FORWARD
// RUN: %clang -O1 -mllvm -pp-guarded-dispatch=false -mllvm -pp-forward-tags=false -Xclang -disable-llvm-passes -S -emit-llvm %s -o - | FileCheck %s --check-prefix=OFF
// RUN: %clang -O2 %s -o %t && %t
// RUN: %clang -O2 -mllvm -pp-forward-tags=false %s -o %t.off && %t.off

#include <stdlib.h>

typedef struct Payload { int value; } Payload;
typedef struct Family { int common; } case {
  first: Payload;
  second: Payload;
} Family;

int Select<Family *a, Family *b>() { return -1; }
int Select<Family.first *a, Family.second *b>() { return 12; }
int Select<Family.second *a, Family.second *b>() { return 22; }

// Partial tuple: the local tag is replaced with the actual initialization
// value, but the dynamic coordinate still needs a load.
// FORWARD-LABEL: define{{.*}} i32 @local(
// FORWARD-NOT: %pp_head =
// FORWARD: %pp_spec_type = getelementptr inbounds %struct.Family, ptr %a, i32 0, i32 1
// FORWARD: [[TAG:%.*]] = load i32, ptr @__pp_tag___pp_struct_Family__first
// FORWARD: store i32 [[TAG]], ptr
// FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
// FORWARD: load i32, ptr {{.*}}, align 4, !pp.dispatch.tag
// FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
// FORWARD: add i32 [[TAG]],
// FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
// FORWARD: call i32 %
// OFF-LABEL: define{{.*}} i32 @local(
// OFF: %pp_head = getelementptr inbounds %struct.__pp_struct_Family__first, ptr %a, i32 0, i32 0
// OFF: %pp_spec_type = getelementptr inbounds %struct.Family, ptr %pp_head, i32 0, i32 1
// OFF: call i32 @__pp_mm_2_Select(
int local(Family *dynamic) {
  Family.first a;
  a.first.value = 1;
  return Select<&a, dynamic>();
}

static volatile int observed;
// A unique-predecessor chain can be traversed, including harmless stores to
// another global. Do not speculate across a conditional join.
// FORWARD-LABEL: define{{.*}} i32 @chain(
// FORWARD: [[CHAIN_TAG:%.*]] = load i32, ptr @__pp_tag___pp_struct_Family__first
// FORWARD: br i1
// FORWARD: load i32, ptr {{.*}}, align 4, !pp.dispatch.tag
// FORWARD: add i32 [[CHAIN_TAG]],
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

// FORWARD-LABEL: define{{.*}} i32 @clobbered(
// FORWARD: call void @mutate(
// FORWARD: [[CLOBBER_PTR:%.*]] = getelementptr inbounds %struct.Family, ptr %a, i32 0, i32 1
// FORWARD-NEXT: {{%.*}} = load i32, ptr [[CLOBBER_PTR]], align 4, !pp.dispatch.tag
int clobbered(Family *dynamic) {
  Family.first a;
  mutate(&a, 1);
  return Select<&a, dynamic>();
}

// Different incoming states must not be replaced by one predecessor's store.
// FORWARD-LABEL: define{{.*}} i32 @joined(
// FORWARD: br i1
// FORWARD: call void @init_spec__pp_struct_Family__second(
// FORWARD: [[JOIN_PTR:%.*]] = getelementptr inbounds %struct.Family, ptr %a, i32 0, i32 1
// FORWARD-NEXT: {{%.*}} = load i32, ptr [[JOIN_PTR]], align 4, !pp.dispatch.tag
int joined(Family *dynamic, int change) {
  Family.first a;
  if (change)
    init_spec(Family.second, &a);
  return Select<&a, dynamic>();
}

// Static specialization alone does not prove a tag.
// FORWARD-LABEL: define{{.*}} i32 @pointer_only(
// FORWARD: load i32, ptr {{.*}}, align 4, !pp.dispatch.tag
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
