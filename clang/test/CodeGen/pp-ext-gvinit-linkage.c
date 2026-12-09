// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s

// Global PPC specializations use static tag-value initializers. They no
// longer require per-variable __pp_gvinit__ constructor functions.

struct Container {} < Int, Float, Double : void >;

struct Container.Int global_int;
struct Container.Float global_float;
struct Container.Double global_double;

// CHECK: @global_int = global {{.*}}ptrtoint (ptr @__pp_tagval___pp_struct_Container__Int to i32)
// CHECK: @global_float = global {{.*}}ptrtoint (ptr @__pp_tagval___pp_struct_Container__Float to i32)
// CHECK: @global_double = global {{.*}}ptrtoint (ptr @__pp_tagval___pp_struct_Container__Double to i32)
// CHECK: @__pp_tagval___pp_struct_Container__Int = external hidden global i8
// CHECK: @__pp_tagval___pp_struct_Container__Float = external hidden global i8
// CHECK: @__pp_tagval___pp_struct_Container__Double = external hidden global i8
