; RUN: opt -passes='default<O1>' -S -verify-each %s | FileCheck %s --check-prefix=ON
; RUN: opt -passes='default<O2>' -S -verify-each %s | FileCheck %s --check-prefix=ON
; RUN: opt -passes='thinlto-pre-link<O1>' -S -verify-each %s | FileCheck %s --check-prefix=ON
; RUN: opt -passes='lto-pre-link<O1>' -S -verify-each %s | FileCheck %s --check-prefix=ON
; RUN: opt -passes='thinlto<O1>' -S -verify-each %s | FileCheck %s --check-prefix=ON
; RUN: opt -passes='lto<O1>' -S -verify-each %s | FileCheck %s --check-prefix=POSTLINK
; RUN: opt -passes='default<O0>' -S -verify-each %s | FileCheck %s --check-prefix=O0
; RUN: opt -passes='default<O1>' -pp-guarded-dispatch=false -pp-forward-tags=false -S -verify-each %s | FileCheck %s --check-prefix=OFF

; The candidate string alone would not expose a direct call to the ordinary
; inliner. Promotion must expose an inlineable, non-identity fast path while
; preserving the table call as the fallback in each optimized pipeline.
define i32 @handler(i32 %x) {
  %value = add i32 %x, 1
  ret i32 %value
}

define i32 @dispatch(ptr %target, i32 %x) {
  %value = call i32 %target(i32 %x)
  ret i32 %value
}

; ON-LABEL: define i32 @caller(
; ON: [[MATCH:%.*]] = icmp eq ptr %target, @handler
; ON: br i1 [[MATCH]], label %[[FAST:[^, ]+]], label %[[FALLBACK:[^, ]+]]
; ON: [[FAST]]:
; ON-NOT: call i32 @handler
; ON: [[INCREMENT:%.*]] = add i32 %x, 1
; ON-NOT: call i32 @handler
; ON: br label %[[MERGE:[^, ]+]]
; ON: [[FALLBACK]]:
; ON: [[RESULT:%.*]] = {{(tail )?}}call i32 %target(i32 %x)
; ON: br label %[[MERGE]]
; ON: [[MERGE]]:
; ON: phi i32
; ON-DAG: [ [[INCREMENT]], %[[FAST]] ]
; ON-DAG: [ [[RESULT]], %[[FALLBACK]] ]
; ON-NOT: !pp.call.candidate
; ON: ret i32
; POSTLINK-LABEL: define i32 @caller(
; POSTLINK: icmp eq ptr %target, @handler
; POSTLINK: call i32 @handler(i32 %x)
; POSTLINK: call i32 %target(i32 %x)
; POSTLINK: phi i32
; POSTLINK: ret i32
; O0-LABEL: define i32 @caller(
; O0: call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate ![[CANDIDATE:[0-9]+]]
; OFF-LABEL: define i32 @caller(
; OFF-NOT: icmp eq ptr
; OFF-NOT: call i32 @handler
; OFF: call i32 %target(i32 %x)
; OFF-NOT: icmp eq ptr
; OFF-NOT: call i32 @handler
; OFF: ret i32

define i32 @caller(ptr %target, i32 %x) {
  %value = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !0
  ret i32 %value
}

!0 = !{!"handler"}
; O0: ![[CANDIDATE]] = !{!"handler"}
