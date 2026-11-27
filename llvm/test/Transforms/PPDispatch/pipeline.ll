; RUN: opt -passes='default<O1>' -S -verify-each %s | FileCheck %s --check-prefix=ON
; RUN: opt -passes='default<O2>' -S -verify-each %s | FileCheck %s --check-prefix=ON
; RUN: opt -passes='thinlto-pre-link<O1>' -S -verify-each %s | FileCheck %s --check-prefix=ON
; RUN: opt -passes='lto-pre-link<O1>' -S -verify-each %s | FileCheck %s --check-prefix=ON
; RUN: opt -passes='thinlto<O1>' -S -verify-each %s | FileCheck %s --check-prefix=ON
; RUN: opt -passes='lto<O1>' -S -verify-each %s | FileCheck %s --check-prefix=ON
; RUN: opt -passes='default<O0>' -S -verify-each %s | FileCheck %s --check-prefix=O0
; RUN: opt -passes='default<O1>' -pp-guarded-dispatch=false -pp-forward-tags=false -S -verify-each %s | FileCheck %s --check-prefix=OFF

; The candidate string alone would not expose a direct call to the ordinary
; inliner. Keep the handler out of line to observe promotion in each pipeline.
define i32 @handler(i32 %x) noinline {
  %value = add i32 %x, 1
  ret i32 %value
}

define i32 @dispatch(ptr %target, i32 %x) {
  %value = call i32 %target(i32 %x)
  ret i32 %value
}

; ON-LABEL: define i32 @caller(
; ON: icmp eq ptr %target, @handler
; ON: call i32 @handler(i32 %x)
; ON: call i32 %target(i32 %x)
; ON-NOT: !pp.call.candidate
; ON: ret i32
; O0-LABEL: define i32 @caller(
; O0: call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate
; OFF-LABEL: define i32 @caller(
; OFF-NOT: icmp eq ptr
; OFF-NOT: call i32 @handler
; OFF: ret i32

define i32 @caller(ptr %target, i32 %x) {
  %value = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !0
  ret i32 %value
}

!0 = !{!"handler"}
