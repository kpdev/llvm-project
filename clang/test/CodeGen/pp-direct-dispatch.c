// REQUIRES: native, system-linux
// RUN: %clang -O1 -fno-pic -fno-pie -mllvm -pp-guarded-dispatch=false -Rpass=pp-dispatch -S -emit-llvm %s -o %t.ll 2> %t.remarks
// RUN: FileCheck %s --check-prefix=STATIC < %t.ll
// RUN: FileCheck %s --check-prefix=REMARK < %t.remarks
// RUN: %clang -O1 -fPIC -S -emit-llvm %s -o - | FileCheck %s --check-prefix=FALLBACK
// RUN: %clang -O1 -fno-pic -fno-pie -mllvm -pp-guarded-dispatch=false -mllvm -pp-direct-dispatch=false -S -emit-llvm %s -o - | FileCheck %s --check-prefix=FALLBACK
// RUN: %clang -O1 -fno-pic -fno-pie -no-pie -fuse-ld=lld -mllvm -pp-guarded-dispatch=false %s %S/Inputs/pp-direct-dispatch-handler.c -o %t && %t
// RUN: %clang -O1 -fno-pic -fno-pie -no-pie -fuse-ld=lld -mllvm -pp-guarded-dispatch=false -mllvm -pp-direct-dispatch=false %s %S/Inputs/pp-direct-dispatch-handler.c -o %t.off && %t.off
// RUN: %clang -O1 -fno-pic -fno-pie -no-pie -fuse-ld=lld -mllvm -pp-guarded-dispatch=false -mllvm -pp-direct-dispatch=false -mllvm -pp-forward-tags=false %s %S/Inputs/pp-direct-dispatch-handler.c -o %t.baseline && %t.baseline

#include <stdlib.h>

typedef struct Payload { int value; } Payload;
typedef struct Family { int common; } case {
  first: Payload;
  second: Payload;
} Family;

static volatile int selected;

int Select<Family *a, Family *b>() { return -1; }
__attribute__((noinline)) int Select<Family.first *a, Family.second *b>() {
  selected = 12;
  return 12;
}
__attribute__((noinline)) int Select<Family.second *a, Family.first *b>() {
  selected = 21;
  return 21;
}
int Select<Family.second *a, Family.second *b>();

// STATIC-LABEL: define{{.*}} i32 @known(
// STATIC-NOT: {{@__start_pp_table_Select|load ptr|icmp}}
// STATIC: call{{.*}} i32 @__pp_mm_2_Select__pp_struct_Family__first__pp_struct_Family__second__pp_spec(
// STATIC-NOT: {{@__start_pp_table_Select|load ptr|icmp}}
// STATIC: }
// FALLBACK-LABEL: define{{.*}} i32 @known(
// FALLBACK: [[HANDLER:%[^ ]+]] = load ptr, ptr
// FALLBACK: call{{.*}} i32 [[HANDLER]](
int known(void) {
  Family.first a;
  Family.second b;
  return Select<&a, &b>();
}

// Casts supply the same source hint as known(), but the initialized objects
// have the opposite tags. Neither handler reads the payload.
// REMARK: remark: direct PP call to proven handler __pp_mm_2_Select__pp_struct_Family__second__pp_struct_Family__first__pp_spec
// STATIC-LABEL: define{{.*}} i32 @cast_tuple(
// STATIC-NOT: {{@__start_pp_table_Select|load ptr|icmp}}
// STATIC: call{{.*}} i32 @__pp_mm_2_Select__pp_struct_Family__second__pp_struct_Family__first__pp_spec(
// STATIC-NOT: {{@__start_pp_table_Select|load ptr|icmp}}
// STATIC: }
int cast_tuple(void) {
  Family.second a;
  Family.first b;
  return Select<(Family.first *)&a, (Family.second *)&b>();
}

// init_spec is still a helper call when the early PP pass runs.
// STATIC-LABEL: define{{.*}} i32 @retagged(
// STATIC: [[RETAGGED:%[^ ]+]] = load ptr, ptr
// STATIC: call{{.*}} i32 [[RETAGGED]](
int retagged(void) {
  Family.first a;
  Family.second b;
  init_spec(Family.second, &a);
  init_spec(Family.first, &b);
  return Select<&a, &b>();
}

__attribute__((noinline)) void retag_second(Family *p, int change);

// The opaque call may change the first tag after its local initialization.
// STATIC-LABEL: define{{.*}} i32 @clobbered(
// STATIC: call void @retag_second(
// STATIC: [[DYNAMIC:%[^ ]+]] = load ptr, ptr
// STATIC: call{{.*}} i32 [[DYNAMIC]](
int clobbered(int change) {
  Family.first a;
  Family.second b;
  retag_second(&a, change);
  return Select<&a, &b>();
}

// Both tags are known, but their specialization is registered in another TU.
// STATIC-LABEL: define{{.*}} i32 @cross_tu(
// STATIC: [[REMOTE:%[^ ]+]] = load ptr, ptr
// STATIC: call{{.*}} i32 [[REMOTE]](
int cross_tu(void) {
  Family.second a, b;
  return Select<&a, &b>();
}

typedef struct Result { long words[5]; } Result;

Result Make<Family *a>(int n) {
  Result r = {{n, 0, 0, 0, -1}};
  return r;
}
__attribute__((noinline)) Result Make<Family.first *a>(int n) {
  Result r = {{n, 1, 2, 3, 5}};
  return r;
}

// STATIC-LABEL: define{{.*}} void @aggregate(
// STATIC-NOT: {{@__start_pp_table_Make|load ptr|icmp}}
// STATIC: call void @__pp_mm_1_Make__pp_struct_Family__first__pp_spec(ptr {{[^,]*}}sret(%struct.Result)
// STATIC-NOT: {{@__start_pp_table_Make|load ptr|icmp}}
// STATIC: }
Result aggregate(int n) {
  Family.first a;
  return Make<&a>(n);
}

int main(void) {
  if (known() != 12 || selected != 12 || cast_tuple() != 21 || selected != 21 ||
      retagged() != 21 || selected != 21)
    abort();
  if (clobbered(0) != 12 || clobbered(1) != 22 || cross_tu() != 22)
    abort();
  Result r = aggregate(7);
  if (r.words[0] != 7 || r.words[4] != 5)
    abort();
  return 0;
}
