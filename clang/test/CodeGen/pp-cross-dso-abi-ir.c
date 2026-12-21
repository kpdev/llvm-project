// RUN: %clang -fPIC -S -emit-llvm %s -o - | FileCheck %s

// PIC cross-DSO metadata is explicitly versioned (v2 symbols + version checks)
// and carries canonical specialization names plus layout/signature
// fingerprints.

struct Circle { int r; };
struct Rectangle { int w, h; };
struct Figure { int color; } < struct Circle; struct Rectangle; >;

void VisitFigure<struct Figure *f>() {}

void VisitFigure<struct Figure.Circle *f>() {}

// CHECK: %pp.spec.registry.head.v2.Figure = type { i64, ptr }
// CHECK: %pp.spec.registry.node.v2.Figure = type { ptr, ptr, i64, ptr, i64 }
// CHECK: @__pp_spec_registry_head_v2_Figure = linkonce_odr global %pp.spec.registry.head.v2.Figure zeroinitializer, comdat, align 8
// CHECK: c"__pp_struct_Figure__Circle
// CHECK: define internal void @__pp_register_spec_v2_Figure(ptr %0, i64 %1, ptr %2, i64 %3)
// CHECK: %pp.version.ok = icmp eq i64 %pp.spec.version, 2
// CHECK: call void @__pp_register_spec_v2_Figure(ptr @create_spec__pp_struct_Figure__Circle, i64 {{[0-9]+}}, ptr @.pp.spec.canonical_name{{.*}}, i64 {{-?[0-9]+}})
// CHECK: define linkonce_odr void @__pp_register_handler_v2___pp_mm_1_VisitFigure(ptr %0, i64 %1, i64 %2, i32 %3) comdat
// CHECK: %pp.version.ok = icmp eq i32 %3, 2
// CHECK: %pp.signature.ok = icmp eq i64 %2, {{-?[0-9]+}}
// CHECK: call void @__pp_register_handler_v2___pp_mm_1_VisitFigure(ptr @__pp_mm_1_VisitFigure__pp_struct_Figure__Circle__pp_spec, i64 {{[0-9]+}}, i64 {{-?[0-9]+}}, i32 2)
