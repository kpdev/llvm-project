; RUN: opt -passes='function(print<assumptions>),pp-dispatch,function(instcombine)' -S -verify-each %s 2>/dev/null | FileCheck %s

; Pre-scan the caller's AssumptionCache before inlining. The callback passed to
; InlineFunction must register the cloned assume: ordinary invalidation does
; not clear AssumptionCache. InstCombine can then fold the redundant comparison.
declare void @llvm.assume(i1)

define i32 @dispatch(ptr %target, i32 %x) {
  %positive = icmp sgt i32 %x, 0
  call void @llvm.assume(i1 %positive)
  %value = call i32 %target(i32 %x)
  ret i32 %value
}

; CHECK-LABEL: define i1 @caller(
; CHECK: call void @llvm.assume
; CHECK: call i32 %target(i32 %x)
; CHECK-NOT: icmp
; CHECK: ret i1 true
define i1 @caller(ptr %target, i32 %x) {
  %value = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !0
  %positive = icmp sgt i32 %x, 0
  ret i1 %positive
}

!0 = !{!""}
