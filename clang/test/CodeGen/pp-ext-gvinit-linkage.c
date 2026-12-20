// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -mrelocation-model static -emit-llvm -o - %s | FileCheck %s

// Global PPC specializations use static tag-value initializers. They no
// longer require per-variable __pp_gvinit__ constructor functions.

struct Container {} < Int, Float, Double : void >;

struct Container.Int global_int;
struct Container.Float global_float;
struct Container.Double global_double;

// CHECK: @global_int = {{.*}}ptrtoint (ptr @__pp_tagval___pp_struct_Container__Int to i64)
// CHECK: @global_float = {{.*}}ptrtoint (ptr @__pp_tagval___pp_struct_Container__Float to i64)
// CHECK: @global_double = {{.*}}ptrtoint (ptr @__pp_tagval___pp_struct_Container__Double to i64)
// CHECK: @__pp_tagval___pp_struct_Container__Int = external {{.*}}global i8
// CHECK: @__pp_tagval___pp_struct_Container__Float = external {{.*}}global i8
// CHECK: @__pp_tagval___pp_struct_Container__Double = external {{.*}}global i8
