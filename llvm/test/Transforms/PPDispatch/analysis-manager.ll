; RUN: opt -passes='function(require<aa>,require<assumptions>,require<domtree>,require<memoryssa>,require<scalar-evolution>),pp-dispatch,function(verify<domtree>,verify<memoryssa>)' -aa-pipeline=basic-aa,scoped-noalias-aa -pp-guarded-dispatch=false -verify-each -S %s | FileCheck %s --check-prefix=SCOPED
; RUN: opt -passes=pp-dispatch -aa-pipeline=basic-aa -pp-guarded-dispatch=false -verify-each -S %s | FileCheck %s --check-prefix=BASIC

; The configured scoped AA proves that the write through %other cannot modify
; the tag. BasicAA alone cannot prove this. Forward both loads to exercise AA
; reacquisition after a replacement, with analyses cached before inlining.
define i32 @dispatch(ptr %tag, ptr %other, ptr %target) {
  store i32 99, ptr %other, !noalias !0
  %first = load i32, ptr %tag, !alias.scope !0, !pp.dispatch.tag !3
  %second = load i32, ptr %tag, !alias.scope !0, !pp.dispatch.tag !3
  %sum = add i32 %first, %second
  %result = call i32 %target(i32 %sum)
  ret i32 %result
}

; SCOPED-LABEL: define i32 @caller(
; SCOPED: store i32 %value, ptr %tag
; SCOPED: store i32 99, ptr %other
; SCOPED-NOT: load i32
; SCOPED: add i32 %value, %value
; SCOPED-NOT: load i32
; SCOPED: call i32 %target(
; SCOPED: ret i32
; BASIC-LABEL: define i32 @caller(
; BASIC: store i32 99, ptr %other
; BASIC: [[FIRST:%.*]] = load i32, ptr %tag
; BASIC: [[SECOND:%.*]] = load i32, ptr %tag
; BASIC: add i32 [[FIRST]], [[SECOND]]
; BASIC: call i32 %target(
; BASIC: ret i32
define i32 @caller(ptr %tag, ptr %other, ptr %target, i32 %value) {
  store i32 %value, ptr %tag
  %result = call i32 @dispatch(ptr %tag, ptr %other, ptr %target), !pp.call.candidate !4
  ret i32 %result
}

!0 = !{!1}
!1 = distinct !{!1, !2, !"tag accesses"}
!2 = distinct !{!2, !"PP dispatch"}
!3 = !{}
!4 = !{!""}
