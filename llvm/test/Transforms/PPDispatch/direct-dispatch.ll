; RUN: opt -passes=pp-dispatch -verify-each -S %s | FileCheck %s --check-prefix=DIRECT --implicit-check-not='!pp.call.candidate'
; RUN: opt -passes=pp-dispatch -pp-guarded-dispatch=false -verify-each -S %s | FileCheck %s --check-prefixes=DIRECT,LOOKUP --implicit-check-not='icmp eq ptr'
; RUN: opt -passes=pp-dispatch -pp-guarded-dispatch=false -pp-direct-dispatch=false -verify-each -S %s | FileCheck %s --check-prefixes=TABLE,LOOKUP --implicit-check-not='icmp eq ptr'
; RUN: opt -passes=pp-dispatch -pp-direct-dispatch=false -verify-each -S %s | FileCheck %s --check-prefixes=GUARD,FORWARDED
; RUN: opt -passes=pp-dispatch -pp-forward-tags=false -verify-each -S %s | FileCheck %s --check-prefixes=GUARD,DYNAMIC
; RUN: opt -passes=pp-dispatch -pp-guarded-dispatch=false -pass-remarks=pp-dispatch -verify-each -disable-output %s 2>&1 | FileCheck %s --check-prefix=REMARK

; REMARK-DAG: remark: {{.*}}direct PP call to proven handler handler_ab
; REMARK-DAG: remark: {{.*}}direct PP call to proven handler handler_ba
; REMARK-DAG: remark: {{.*}}direct PP call to proven handler handler_a_void

target triple = "x86_64-unknown-linux-gnu"

@__start_pp_table_Pick = external hidden constant ptr
@__start_pp_specs_Choice = external hidden global ptr
@__stop_pp_specs_Choice = external hidden global ptr
@__pp_tagval_Choice_A = external hidden global i8
@__pp_tagval_Choice_B = external hidden global i8

@.void = private unnamed_addr constant [5 x i8] c"void\00"
@.a = private unnamed_addr constant [2 x i8] c"A\00"
@.b = private unnamed_addr constant [2 x i8] c"B\00"
@__pp_marker_Choice = dso_local global [2 x ptr] [ptr @.void, ptr @make_spec], section "pp_specs_Choice", align 8
@__pp_marker_Choice_A = dso_local global [2 x ptr] [ptr @.a, ptr @make_spec], section "pp_specs_Choice", align 8
@__pp_marker_Choice_B = dso_local global [2 x ptr] [ptr @.b, ptr @make_spec], section "pp_specs_Choice", align 8

@impl_ab = internal global [3 x ptr] [ptr @handler_ab, ptr @__pp_marker_Choice_A, ptr @__pp_marker_Choice_B], section "pp_impl_Pick", align 8
@impl_ba = internal global [3 x ptr] [ptr @handler_ba, ptr @__pp_marker_Choice_B, ptr @__pp_marker_Choice_A], section "pp_impl_Pick", align 8
@impl_a_void = internal global [3 x ptr] [ptr @handler_a_void, ptr @__pp_marker_Choice_A, ptr @__pp_marker_Choice], section "pp_impl_Pick", align 8
@unretained = internal global [3 x ptr] [ptr @handler_hint, ptr @__pp_marker_Choice_A, ptr @__pp_marker_Choice_A], section "pp_impl_Pick", align 8
@llvm.used = appending global [6 x ptr] [ptr @impl_ab, ptr @impl_ba, ptr @impl_a_void, ptr @__pp_marker_Choice, ptr @__pp_marker_Choice_A, ptr @__pp_marker_Choice_B], section "llvm.metadata"

declare ptr @make_spec()
declare void @retag(ptr)

define dso_local i32 @handler_ab(ptr %a, ptr %b) noinline {
  ret i32 10
}

define dso_local i32 @handler_ba(ptr %a, ptr %b) noinline {
  ret i32 20
}

define dso_local i32 @handler_a_void(ptr %a, ptr %b) noinline {
  ret i32 30
}

define dso_local i32 @handler_hint(ptr %a, ptr %b) {
  ret i32 40
}

define dso_local i32 @dispatch_pick(ptr %a, ptr %b) {
  %tag.a = load i32, ptr %a, align 4, !pp.dispatch.tag !0
  %tag.b = load i32, ptr %b, align 4, !pp.dispatch.tag !0
  %wide.a = zext i32 %tag.a to i64
  %wide.b = zext i32 %tag.b to i64
  %start = ptrtoint ptr @__start_pp_specs_Choice to i64
  %stop = ptrtoint ptr @__stop_pp_specs_Choice to i64
  %bytes = sub i64 %stop, %start
  %count = udiv exact i64 %bytes, 16
  %row = mul i64 %wide.a, %count
  %index = add i64 %row, %wide.b
  %slot = getelementptr inbounds ptr, ptr @__start_pp_table_Pick, i64 %index
  %target = load ptr, ptr %slot, align 8, !pp.dispatch.table !1
  %result = call i32 %target(ptr %a, ptr %b)
  ret i32 %result
}

; The inlineable hint is wrong. Dispatch must call the actual noinline handler
; without reading or testing the table entry. With exact promotion disabled,
; keep the table lookup, with or without speculative promotion.
; DIRECT-LABEL: define i32 @ordered(
; DIRECT-NOT: load
; DIRECT-NOT: icmp eq ptr
; DIRECT: [[AB:%[^ ]+]] = call i32 @handler_ab(
; DIRECT-NEXT: ret i32 [[AB]]
; DIRECT-NEXT: }
; TABLE-LABEL: define i32 @ordered(
; TABLE-NOT: load i32
; TABLE: [[AB_SLOT:%[^ ]+]] = getelementptr inbounds ptr, ptr @__start_pp_table_Pick, i64
; TABLE-NEXT: [[AB_TARGET:%[^ ]+]] = load ptr, ptr [[AB_SLOT]]
; TABLE-NEXT: [[AB_RESULT:%[^ ]+]] = call i32 [[AB_TARGET]](
; TABLE-NEXT: ret i32 [[AB_RESULT]]
; GUARD-LABEL: define i32 @ordered(
; FORWARDED-NOT: load i32
; DYNAMIC: load i32, ptr
; DYNAMIC: load i32, ptr
; GUARD: [[SLOT:%[^ ]+]] = load ptr, ptr
; GUARD: icmp eq ptr [[SLOT]], @handler_hint
; GUARD: call i32 @handler_hint(
; GUARD: call i32 [[SLOT]](
define i32 @ordered() {
  %a = alloca i32, align 4
  %b = alloca i32, align 4
  store i32 ptrtoint (ptr @__pp_tagval_Choice_A to i32), ptr %a, align 4
  store i32 ptrtoint (ptr @__pp_tagval_Choice_B to i32), ptr %b, align 4
  %result = call i32 @dispatch_pick(ptr %a, ptr %b), !pp.call.candidate !2
  ret i32 %result
}

; Overwriting the tags selects the new tuple, even with the same hint.
; DIRECT-LABEL: define i32 @reversed(
; DIRECT-NOT: load
; DIRECT-NOT: icmp eq ptr
; DIRECT: [[BA:%[^ ]+]] = call i32 @handler_ba(
; DIRECT-NEXT: ret i32 [[BA]]
; DIRECT-NEXT: }
; TABLE-LABEL: define i32 @reversed(
; TABLE-NOT: load i32
; TABLE: [[BA_SLOT:%[^ ]+]] = getelementptr inbounds ptr, ptr @__start_pp_table_Pick, i64
; TABLE-NEXT: [[BA_TARGET:%[^ ]+]] = load ptr, ptr [[BA_SLOT]]
; TABLE-NEXT: [[BA_RESULT:%[^ ]+]] = call i32 [[BA_TARGET]](
; TABLE-NEXT: ret i32 [[BA_RESULT]]
define i32 @reversed() {
  %a = alloca i32, align 4
  %b = alloca i32, align 4
  store i32 ptrtoint (ptr @__pp_tagval_Choice_A to i32), ptr %a, align 4
  store i32 ptrtoint (ptr @__pp_tagval_Choice_B to i32), ptr %b, align 4
  store i32 ptrtoint (ptr @__pp_tagval_Choice_B to i32), ptr %a, align 4
  store i32 ptrtoint (ptr @__pp_tagval_Choice_A to i32), ptr %b, align 4
  %result = call i32 @dispatch_pick(ptr %a, ptr %b), !pp.call.candidate !2
  ret i32 %result
}

; Literal zero denotes the "void" marker, not a missing tag.
; DIRECT-LABEL: define i32 @literal_zero(
; DIRECT-NOT: load
; DIRECT-NOT: icmp eq ptr
; DIRECT: [[A_VOID:%[^ ]+]] = call i32 @handler_a_void(
; DIRECT-NEXT: ret i32 [[A_VOID]]
; DIRECT-NEXT: }
; TABLE-LABEL: define i32 @literal_zero(
; TABLE-NOT: load i32
; TABLE: [[VOID_SLOT:%[^ ]+]] = getelementptr inbounds ptr, ptr @__start_pp_table_Pick, i64
; TABLE-NEXT: [[VOID_TARGET:%[^ ]+]] = load ptr, ptr [[VOID_SLOT]]
; TABLE-NEXT: [[VOID_RESULT:%[^ ]+]] = call i32 [[VOID_TARGET]](
; TABLE-NEXT: ret i32 [[VOID_RESULT]]
define i32 @literal_zero() {
  %a = alloca i32, align 4
  %b = alloca i32, align 4
  store i32 ptrtoint (ptr @__pp_tagval_Choice_A to i32), ptr %a, align 4
  store i32 0, ptr %b, align 4
  %result = call i32 @dispatch_pick(ptr %a, ptr %b), !pp.call.candidate !2
  ret i32 %result
}

; The first tag could have changed since initialization, so the exact tuple is
; no longer known even though the hint names the initial tuple's handler.
; LOOKUP-LABEL: define i32 @clobbered(
; LOOKUP: call void @retag(
; LOOKUP: load i32, ptr
; LOOKUP: [[CLOBBERED:%[^ ]+]] = load ptr, ptr
; LOOKUP: call i32 [[CLOBBERED]](
define i32 @clobbered() {
  %a = alloca i32, align 4
  %b = alloca i32, align 4
  store i32 ptrtoint (ptr @__pp_tagval_Choice_A to i32), ptr %a, align 4
  store i32 ptrtoint (ptr @__pp_tagval_Choice_B to i32), ptr %b, align 4
  call void @retag(ptr %a)
  %result = call i32 @dispatch_pick(ptr %a, ptr %b), !pp.call.candidate !3
  ret i32 %result
}

; An unretained record is not proof that the handler will be registered.
; LOOKUP-LABEL: define i32 @missing_registration(
; LOOKUP-NOT: load i32
; LOOKUP: [[UNRETAINED:%[^ ]+]] = load ptr, ptr
; LOOKUP: call i32 [[UNRETAINED]](
define i32 @missing_registration() {
  %a = alloca i32, align 4
  %b = alloca i32, align 4
  store i32 ptrtoint (ptr @__pp_tagval_Choice_A to i32), ptr %a, align 4
  store i32 ptrtoint (ptr @__pp_tagval_Choice_A to i32), ptr %b, align 4
  %result = call i32 @dispatch_pick(ptr %a, ptr %b), !pp.call.candidate !2
  ret i32 %result
}

define dso_local i32 @dispatch_unmarked(ptr %a, ptr %b) {
  %tag.a = load i32, ptr %a, align 4, !pp.dispatch.tag !0
  %tag.b = load i32, ptr %b, align 4, !pp.dispatch.tag !0
  %wide.a = zext i32 %tag.a to i64
  %wide.b = zext i32 %tag.b to i64
  %start = ptrtoint ptr @__start_pp_specs_Choice to i64
  %stop = ptrtoint ptr @__stop_pp_specs_Choice to i64
  %bytes = sub i64 %stop, %start
  %count = udiv exact i64 %bytes, 16
  %row = mul i64 %wide.a, %count
  %index = add i64 %row, %wide.b
  %slot = getelementptr inbounds ptr, ptr @__start_pp_table_Pick, i64 %index
  %target = load ptr, ptr %slot, align 8
  %result = call i32 %target(ptr %a, ptr %b)
  ret i32 %result
}

; Neither the table symbol nor an otherwise proven tuple makes an unmarked
; load eligible for direct dispatch.
; LOOKUP-LABEL: define i32 @missing_table_metadata(
; LOOKUP-NOT: load i32
; LOOKUP: [[UNMARKED:%[^ ]+]] = load ptr, ptr
; LOOKUP: call i32 [[UNMARKED]](
define i32 @missing_table_metadata() {
  %a = alloca i32, align 4
  %b = alloca i32, align 4
  store i32 ptrtoint (ptr @__pp_tagval_Choice_A to i32), ptr %a, align 4
  store i32 ptrtoint (ptr @__pp_tagval_Choice_B to i32), ptr %b, align 4
  %result = call i32 @dispatch_unmarked(ptr %a, ptr %b), !pp.call.candidate !3
  ret i32 %result
}

!0 = !{}
!1 = !{!"pp_impl_Pick", i32 2}
!2 = !{!"handler_hint"}
!3 = !{!"handler_ab"}
