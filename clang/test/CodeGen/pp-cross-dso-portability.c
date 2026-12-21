// RUN: %clang -cc1 -triple x86_64-unknown-linux-gnu -mrelocation-model pic -emit-llvm -o - %s | FileCheck %s --check-prefix=LP64-PIC
// RUN: %clang -cc1 -triple x86_64-pc-windows-msvc -mrelocation-model pic -emit-llvm -o - %s | FileCheck %s --check-prefix=LLP64-PIC
// RUN: %clang -cc1 -triple i386-unknown-linux-gnu -mrelocation-model pic -emit-llvm -o - %s | FileCheck %s --check-prefix=ILP32-PIC
// RUN: %clang -cc1 -triple x86_64-pc-windows-msvc -mrelocation-model static -emit-llvm -o - %s | FileCheck %s --check-prefix=LLP64-STATIC
// RUN: %clang -cc1 -triple i386-unknown-linux-gnu -mrelocation-model static -emit-llvm -o - %s | FileCheck %s --check-prefix=ILP32-STATIC
// RUN: %clang -cc1 -triple x86_64-pc-windows-msvc -mrelocation-model pic -emit-obj -o %t-win.obj %s
// RUN: %clang -cc1 -triple i386-unknown-linux-gnu -mrelocation-model static -emit-obj -o %t-i386.o %s

// The specialization tag is fixed-width 64-bit on LP64 (long is 64-bit),
// LLP64 (long is 32-bit), and ILP32 (pointers and long are 32-bit).
// Generated allocation sizes use target size_t and registry/marker alignments
// follow the target data layout.

struct Circle { int r; };
struct Rectangle { int w, h; };
struct Figure { int color; } < struct Circle; struct Rectangle; >;

void VisitFigure<struct Figure *f>() {}
void VisitFigure<struct Figure.Circle *f>() {}

struct Figure.Circle global_circle;

long long read_tag(struct Figure *f) {
  return f->__pp_specialization_type;
}

long long compare_figures(struct Figure *a, struct Figure *b) {
  return spec_index_cmp(a, b);
}

int figure_count(void) { return get_spec_size(Figure); }

void *make_circle(void) { return create_spec(Figure.Circle); }

// LP64-PIC: %struct.Figure = type { i32, i64 }
// LP64-PIC: @__pp_spec_registry_head_v2_Figure = {{.*}}align 8
// LP64-PIC: @__pp_marker___pp_struct_Figure__Circle = {{.*}}align 8
// LP64-PIC: @global_circle = {{.*}}i64 1161795035489801308
// LP64-PIC: call ptr @malloc(i64 noundef 16)
// LP64-PIC: store i64 1161795035489801308, ptr %pp_spec_type, align 8
// LP64-PIC: call void @__pp_register_handler_v2___pp_mm_1_VisitFigure(ptr @__pp_mm_1_VisitFigure__pp_struct_Figure__Circle__pp_spec, i64 1161795035489801308, i64 {{-?[0-9]+}}, i32 2)
// LP64-PIC: define {{.*}}i64 @read_tag(ptr noundef %f)
// LP64-PIC: load i64, ptr %__pp_specialization_type, align 8
// LP64-PIC: define {{.*}}i64 @spec_index_cmpFigure(ptr noundef %0, ptr noundef %1)
// LP64-PIC: load i64, ptr %pp_spec_type, align 8
// LP64-PIC: load i64, ptr %pp_spec_type1, align 8

// LLP64-PIC: %struct.Figure = type { i32, i64 }
// LLP64-PIC: @__pp_spec_registry_head_v2_Figure = {{.*}}align 8
// LLP64-PIC: @__pp_marker___pp_struct_Figure__Circle = {{.*}}align 8
// LLP64-PIC: @global_circle = {{.*}}i64 1161795035489801308
// LLP64-PIC: call ptr @malloc(i64 noundef 16)
// LLP64-PIC: store i64 1161795035489801308, ptr %pp_spec_type, align 8
// LLP64-PIC: call void @__pp_register_handler_v2___pp_mm_1_VisitFigure(ptr @__pp_mm_1_VisitFigure__pp_struct_Figure__Circle__pp_spec, i64 1161795035489801308, i64 {{-?[0-9]+}}, i32 2)
// LLP64-PIC: define {{.*}}i64 @read_tag(ptr noundef %f)
// LLP64-PIC: load i64, ptr %__pp_specialization_type, align 8
// LLP64-PIC: define {{.*}}i64 @spec_index_cmpFigure(ptr noundef %0, ptr noundef %1)
// LLP64-PIC: load i64, ptr %pp_spec_type, align 8
// LLP64-PIC: load i64, ptr %pp_spec_type1, align 8

// ILP32-PIC: %struct.Figure = type { i32, i64 }
// ILP32-PIC: @__pp_spec_registry_head_v2_Figure = {{.*}}align 4
// ILP32-PIC: @__pp_marker___pp_struct_Figure__Circle = {{.*}}align 4
// ILP32-PIC: @global_circle = {{.*}}i64 1161795035489801308
// ILP32-PIC: call ptr @malloc(i32 noundef 12)
// ILP32-PIC: store i64 1161795035489801308, ptr %pp_spec_type, align 4
// ILP32-PIC: call void @__pp_register_handler_v2___pp_mm_1_VisitFigure(ptr @__pp_mm_1_VisitFigure__pp_struct_Figure__Circle__pp_spec, i64 1161795035489801308, i64 {{-?[0-9]+}}, i32 2)
// ILP32-PIC: define {{.*}}i64 @read_tag(ptr noundef %f)
// ILP32-PIC: load i64, ptr %__pp_specialization_type, align 4
// ILP32-PIC: define {{.*}}i64 @spec_index_cmpFigure(ptr noundef %0, ptr noundef %1)
// ILP32-PIC: load i64, ptr %pp_spec_type, align 4
// ILP32-PIC: load i64, ptr %pp_spec_type1, align 4
// ILP32-PIC-NOT: "x86-64"

// LLP64-STATIC: %struct.Figure = type { i32, i64 }
// LLP64-STATIC: @__pp_marker___pp_struct_Figure__Circle = {{.*}}align 8
// LLP64-STATIC: @global_circle = {{.*}}i64 ptrtoint (ptr @__pp_tagval___pp_struct_Figure__Circle to i64)
// LLP64-STATIC: call ptr @malloc(i64 noundef 16)
// LLP64-STATIC: store i64 ptrtoint (ptr @__pp_tagval___pp_struct_Figure__Circle to i64), ptr %pp_spec_type, align 8
// LLP64-STATIC: define {{.*}}i64 @read_tag(ptr noundef %f)
// LLP64-STATIC: load i64, ptr %__pp_specialization_type, align 8
// LLP64-STATIC: define {{.*}}i64 @spec_index_cmpFigure(ptr noundef %0, ptr noundef %1)
// LLP64-STATIC: load i64, ptr %pp_spec_type, align 8
// LLP64-STATIC: load i64, ptr %pp_spec_type1, align 8

// ILP32-STATIC: %struct.Figure = type { i32, i64 }
// ILP32-STATIC: @__pp_marker___pp_struct_Figure__Circle = {{.*}}align 4
// ILP32-STATIC: @global_circle = {{.*}}i64 bitcast (<2 x i32> <i32 ptrtoint (ptr @__pp_tagval___pp_struct_Figure__Circle to i32), i32 0> to i64)
// ILP32-STATIC: call ptr @malloc(i32 noundef 12)
// ILP32-STATIC: %pp.tag.zext = zext i32 ptrtoint (ptr @__pp_tagval___pp_struct_Figure__Circle to i32) to i64
// ILP32-STATIC: store i64 %pp.tag.zext, ptr %pp_spec_type, align 4
// ILP32-STATIC: define {{.*}}i64 @read_tag(ptr noundef %f)
// ILP32-STATIC: load i64, ptr %__pp_specialization_type, align 4
// ILP32-STATIC: define {{.*}}i64 @spec_index_cmpFigure(ptr noundef %0, ptr noundef %1)
// ILP32-STATIC: load i64, ptr %pp_spec_type, align 4
// ILP32-STATIC: load i64, ptr %pp_spec_type1, align 4
// ILP32-STATIC-NOT: "x86-64"
