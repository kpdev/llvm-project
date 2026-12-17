// RUN: %clang -O1 -Xclang -disable-llvm-passes -S -emit-llvm %s -o - | FileCheck %s --check-prefix=RAW
// RUN: %clang -O1 -S -emit-llvm %s -o - | FileCheck %s --check-prefix=PIPELINE
// RUN: %clang -O0 -S -emit-llvm %s -o - | FileCheck %s --check-prefix=O0
// RUN: %clang -O2 -fuse-ld=lld -no-pie %s -o %t && %t
// RUN: %clang -O2 -fuse-ld=lld -no-pie -mllvm -pp-guarded-dispatch=false -mllvm -pp-forward-tags=false %s -o %t.off && %t.off
// RUN: %clang -O2 -fuse-ld=lld -no-pie -DREMOTE %s %S/Inputs/pp-guarded-dispatch-handler.c -o %t.remote && %t.remote
// RUN: %clang -O1 -Rpass=pp-dispatch -Rpass-missed=pp-dispatch -S -emit-llvm %s -o %t.ll 2>&1 | FileCheck %s --check-prefix=REMARK

#include <stdlib.h>

typedef struct Payload { int value; } Payload;
typedef struct Family { int common; } case {
  first: Payload;
  second: Payload;
} Family;

int Compute<Family *a, Family *b>(int extra) { return extra - 1; }
int Compute<Family.first *a, Family.second *b>(int extra);
int Compute<Family.second *a, Family.second *b>(int extra) {
  return 200 + extra;
}

static int evaluations;
static Family.first *next(Family.first *p) {
  ++evaluations;
  return p;
}

// CodeGen only emits the candidate; the LLVM pipeline promotes the call.
// REMARK-DAG: remark: inlined PP dispatcher __pp_mm_2_Compute
// REMARK-DAG: remark: guarded PP call to inlineable handler __pp_mm_2_Compute__pp_struct_Family__first__pp_struct_Family__second__pp_spec
// REMARK-DAG: remark: {{.*}}noinline{{.*}}
// RAW-LABEL: define{{.*}} i32 @known(
// RAW: call i32 @__pp_mm_2_Compute({{.*}}!pp.call.candidate ![[CANDIDATE:[0-9]+]]
// PIPELINE-LABEL: define{{.*}} i32 @known(
// PIPELINE: icmp eq ptr {{.*}}, @__pp_mm_2_Compute__pp_struct_Family__first__pp_struct_Family__second__pp_spec
// O0-LABEL: define{{.*}} i32 @known(
// O0-NOT: !pp.call.candidate
// O0: call i32 @__pp_mm_2_Compute(
// O0-NOT: !pp.call.candidate
int known(Family.first *a, Family.second *b, int extra) {
  return Compute<next(a), b>(extra);
}

// Generic arguments do not acquire a speculative candidate.
// RAW-LABEL: define{{.*}} i32 @unknown(
// RAW-NOT: !pp.call.candidate
// RAW: call i32 @__pp_mm_2_Compute(
// RAW-NOT: !pp.call.candidate
int unknown(Family *a, Family *b) { return Compute<a, b>(9); }

// Preserve the source statement's noinline attribute for the LLVM pass.
// RAW-LABEL: define{{.*}} i32 @keep_call(
// RAW: call i32 @__pp_mm_2_Compute({{.*}} #[[NOINLINE:[0-9]+]], !pp.call.candidate
int keep_call(Family.first *a, Family.second *b) {
  [[clang::noinline]] return Compute<a, b>(1);
}

#ifndef REMOTE
int Compute<Family.first *a, Family.second *b>(int extra) {
  return a->first.value + b->second.value + extra;
}
#endif

typedef struct Result { long words[5]; } Result;
Result Make<Family *a>(int n) {
  Result r = {{n, 0, 0, 0, 0}};
  return r;
}
Result Make<Family.first *a>(int n) {
  Result r = {{n, 1, 2, 3, a->first.value}};
  return r;
}
Result aggregate(Family.first *a) { return Make<a>(7); }

void Update<Family *a>(int *out) { *out = -1; }
void Update<Family.first *a>(int *out) { *out = a->first.value; }
void update(Family.first *a, int *out) { Update<a>(out); }

int main(void) {
  Family.first a;
  Family.second b;
  a.first.value = 10;
  b.second.value = 20;
  if (known(&a, &b, 3) != 33 || evaluations != 1)
    abort();
  Result r = aggregate(&a);
  if (r.words[0] != 7 || r.words[4] != 10)
    abort();
  int out = 0;
  update(&a, &out);
  if (out != 10)
    abort();

  // Static pointer type is still first, but the selected target is now second.
  init_spec(Family.second, &a);
  if (known(&a, &b, 3) != 203 || evaluations != 2)
    abort();
  if (unknown(&a, &b) != 209)
    abort();

  // The zero variant has no concrete Compute handler: use the default.
  Family plain;
  if (known((Family.first *)&plain, &b, 3) != 2 || evaluations != 3)
    abort();
  return 0;
}

// RAW: attributes #[[NOINLINE]] = { noinline }
// RAW: ![[CANDIDATE]] = !{!"__pp_mm_2_Compute__pp_struct_Family__first__pp_struct_Family__second__pp_spec"}
