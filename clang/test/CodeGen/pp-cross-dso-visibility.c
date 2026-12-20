// RUN: %clang -fPIC -S -emit-llvm %s -o - | FileCheck %s

// Hidden owner multimethods must keep their cross-DSO registry symbols within
// the owner's visibility boundary. Non-default visibility also requires the
// registry symbol to be dso_local; the verifier rejects the module otherwise.

struct Circle { int r; };
struct Rectangle { int w, h; };
struct Figure { int color; } < struct Circle; struct Rectangle; >;

__attribute__((visibility("hidden")))
void HiddenMethod<struct Figure *f>() {}

void HiddenMethod<struct Figure.Circle *f>() {}

// CHECK: @__pp_registry_head_v1___pp_mm_1_HiddenMethod = linkonce_odr hidden global ptr null, comdat
// CHECK: define hidden void @__pp_mm_1_HiddenMethod(ptr noundef %f)
// CHECK: define linkonce_odr hidden void @__pp_register_handler_v1___pp_mm_1_HiddenMethod(ptr %0, i64 %1) comdat
