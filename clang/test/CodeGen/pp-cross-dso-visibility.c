// RUN: %clang -fPIC -S -emit-llvm %s -o - | FileCheck %s

// Cross-DSO registry symbols must stay within the owner multimethod's ELF
// visibility boundary. Non-default visibility also requires dso_local; the
// verifier rejects the module otherwise.

struct Circle { int r; };
struct Rectangle { int w, h; };
struct Figure { int color; } < struct Circle; struct Rectangle; >;

__attribute__((visibility("hidden")))
void HiddenMethod<struct Figure *f>() {}

void HiddenMethod<struct Figure.Circle *f>() {}

__attribute__((visibility("protected")))
void ProtectedMethod<struct Figure *f>() {}

void ProtectedMethod<struct Figure.Rectangle *f>() {}

// CHECK-DAG: @__pp_registry_head_v2___pp_mm_1_HiddenMethod = linkonce_odr hidden global ptr null, comdat
// CHECK-DAG: @__pp_registry_head_v2___pp_mm_1_ProtectedMethod = linkonce_odr hidden global ptr null, comdat
// CHECK: define hidden void @__pp_mm_1_HiddenMethod(ptr noundef %f)
// CHECK: define linkonce_odr hidden void @__pp_register_handler_v2___pp_mm_1_HiddenMethod(ptr %0, i64 %1, i64 %2, i32 %3) comdat
// CHECK: define protected void @__pp_mm_1_ProtectedMethod(ptr noundef %f)
// CHECK: define linkonce_odr protected void @__pp_register_handler_v2___pp_mm_1_ProtectedMethod(ptr %0, i64 %1, i64 %2, i32 %3) comdat
