; RUN: opt -passes=pp-dispatch -S -verify-each %s | FileCheck %s

; A dispatcher from profiled IR must not have its cloned counts scaled to zero
; simply because the PP pass failed to provide the inliner profile analyses.
define i32 @dispatch(ptr %target, i32 %x) !prof !0 {
  %value = call i32 %target(i32 %x), !prof !1
  ret i32 %value
}

define i32 @handler(i32 %x) {
  ret i32 %x
}

; CHECK-LABEL: define i32 @known_count(
; CHECK-NOT: icmp eq ptr
; CHECK: call i32 %target(i32 %x), !prof ![[SCALED:[0-9]+]]
; CHECK: ret i32
define i32 @known_count(ptr %target, i32 %x) !prof !2 {
  %value = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !3
  ret i32 %value
}

; Unknown caller count: preserve the profiled dispatcher's boundary.
; CHECK-LABEL: define i32 @unknown_count(
; CHECK: call i32 @dispatch(ptr %target, i32 %x)
; CHECK-NOT: !pp.call.candidate
; CHECK: ret i32
define i32 @unknown_count(ptr %target, i32 %x) {
  %value = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !3
  ret i32 %value
}

; CHECK: ![[SCALED]] = !{!"VP", i32 0, i64 25, i64 123, i64 20}
!0 = !{!"function_entry_count", i64 100}
!1 = !{!"VP", i32 0, i64 100, i64 123, i64 80}
!2 = !{!"function_entry_count", i64 25}
!3 = !{!"handler"}
