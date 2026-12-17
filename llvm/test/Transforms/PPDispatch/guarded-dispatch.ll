; RUN: opt -passes=pp-dispatch -S -verify-each %s | FileCheck %s --check-prefixes=GUARD,FORWARDED,BOUND --implicit-check-not='!pp.call.candidate' --implicit-check-not='!prof'
; RUN: opt -passes='pp-dispatch,pp-dispatch' -S -verify-each %s | FileCheck %s --check-prefixes=GUARD,FORWARDED,BOUND --implicit-check-not='!pp.call.candidate' --implicit-check-not='!prof'
; RUN: opt -passes=pp-dispatch -pp-forward-tags=false -S -verify-each %s | FileCheck %s --check-prefixes=GUARD,NOFORWARD,BOUND --implicit-check-not='!pp.call.candidate' --implicit-check-not='!prof'
; RUN: opt -passes=pp-dispatch -pp-guarded-dispatch=false -S -verify-each %s | FileCheck %s --check-prefixes=INLINE,FORWARDED,BOUND --implicit-check-not='!pp.call.candidate' --implicit-check-not='icmp eq ptr'
; RUN: opt -passes=pp-dispatch -pp-guarded-dispatch=false -pp-forward-tags=false -S -verify-each %s | FileCheck %s --check-prefixes=OFF,BOUND --implicit-check-not='!pp.call.candidate' --implicit-check-not='icmp eq ptr'
;
; The lookup, not the candidate name, remains the source of truth. No profile
; data justifies weights for the speculative direct edge.

define i32 @dispatch(ptr %target, i32 %x) {
  %result = call i32 %target(i32 %x)
  ret i32 %result
}

define i32 @handler(i32 %x) {
  %result = add i32 %x, 1
  ret i32 %result
}

declare i32 @external_handler(i32)

; GUARD-LABEL: define i32 @known(
; GUARD: icmp eq ptr %target, @handler
; GUARD: br i1
; GUARD: call i32 @handler(i32 %x)
; GUARD: call i32 %target(i32 %x)
; GUARD: phi i32
; GUARD-NOT: icmp eq ptr
; GUARD: ret i32
; INLINE-LABEL: define i32 @known(
; INLINE-NOT: call i32 @dispatch
; INLINE: call i32 %target(i32 %x)
; INLINE: ret i32
; OFF-LABEL: define i32 @known(
; OFF: call i32 @dispatch(ptr %target, i32 %x)
; OFF-NEXT: ret i32
 define i32 @known(ptr %target, i32 %x) {
  %result = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !0
  ret i32 %result
}

; BOUND-LABEL: define i32 @unmarked(
; BOUND-NOT: icmp eq ptr
; BOUND: call i32 @dispatch(ptr %target, i32 %x)
; BOUND-NEXT: ret i32
 define i32 @unmarked(ptr %target, i32 %x) {
  %result = call i32 @dispatch(ptr %target, i32 %x)
  ret i32 %result
}

; A missing definition cannot be promoted, but forwarding can still inline.
; FORWARDED-LABEL: define i32 @missing(
; FORWARDED-NOT: icmp eq ptr
; FORWARDED: call i32 %target(i32 %x)
; FORWARDED-NEXT: ret i32
; NOFORWARD-LABEL: define i32 @missing(
; NOFORWARD: call i32 @dispatch(ptr %target, i32 %x)
; OFF-LABEL: define i32 @missing(
; OFF: call i32 @dispatch(ptr %target, i32 %x)
 define i32 @missing(ptr %target, i32 %x) {
  %result = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !1
  ret i32 %result
}

; FORWARDED-LABEL: define i32 @external(
; FORWARDED-NOT: icmp eq ptr
; FORWARDED: call i32 %target(i32 %x)
; FORWARDED-NEXT: ret i32
; NOFORWARD-LABEL: define i32 @external(
; NOFORWARD: call i32 @dispatch(ptr %target, i32 %x)
; OFF-LABEL: define i32 @external(
; OFF: call i32 @dispatch(ptr %target, i32 %x)
 define i32 @external(ptr %target, i32 %x) {
  %result = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !2
  ret i32 %result
}

define i32 @dispatch_noinline(ptr %target, i32 %x) noinline {
  %result = call i32 %target(i32 %x)
  ret i32 %result
}

; BOUND-LABEL: define i32 @callee_noinline(
; BOUND-NOT: icmp eq ptr
; BOUND: call i32 @dispatch_noinline(ptr %target, i32 %x)
; BOUND-NEXT: ret i32
 define i32 @callee_noinline(ptr %target, i32 %x) {
  %result = call i32 @dispatch_noinline(ptr %target, i32 %x), !pp.call.candidate !0
  ret i32 %result
}

; BOUND-LABEL: define i32 @callsite_noinline(
; BOUND-NOT: icmp eq ptr
; BOUND: call i32 @dispatch(ptr %target, i32 %x) #[[NOINLINE:[0-9]+]]
; BOUND-NEXT: ret i32
 define i32 @callsite_noinline(ptr %target, i32 %x) {
  %result = call i32 @dispatch(ptr %target, i32 %x) noinline, !pp.call.candidate !0
  ret i32 %result
}

; BOUND-LABEL: define i32 @caller_optnone(
; BOUND-NOT: icmp eq ptr
; BOUND: call i32 @dispatch(ptr %target, i32 %x)
; BOUND-NEXT: ret i32
 define i32 @caller_optnone(ptr %target, i32 %x) noinline optnone {
  %result = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !0
  ret i32 %result
}

; BOUND-LABEL: define i32 @tail_boundary(
; BOUND-NOT: icmp eq ptr
; BOUND: musttail call i32 @dispatch(ptr %target, i32 %x)
; BOUND-NEXT: ret i32
 define i32 @tail_boundary(ptr %target, i32 %x) {
  %result = musttail call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !0
  ret i32 %result
}

%Result = type { i64, i64, i64, i64, i64 }

define void @dispatch_sret(ptr sret(%Result) align 8 %out, ptr %target, i32 %x) {
  call void %target(ptr sret(%Result) align 8 %out, i32 signext %x)
  ret void
}

define void @handler_sret(ptr sret(%Result) align 8 %out, i32 signext %x) {
  %value = sext i32 %x to i64
  store i64 %value, ptr %out, align 8
  ret void
}

; GUARD-LABEL: define void @aggregate(
; GUARD: icmp eq ptr %target, @handler_sret
; GUARD: call void @handler_sret(ptr sret(%Result) align 8 %out, i32 signext %x)
; GUARD: call void %target(ptr sret(%Result) align 8 %out, i32 signext %x)
; GUARD-NOT: phi
; GUARD-NOT: icmp eq ptr
; GUARD: ret void
; OFF-LABEL: define void @aggregate(
; OFF: call void @dispatch_sret(ptr sret(%Result) align 8 %out, ptr %target, i32 %x)
 define void @aggregate(ptr sret(%Result) align 8 %out, ptr %target, i32 %x) {
  call void @dispatch_sret(ptr sret(%Result) align 8 %out, ptr %target, i32 %x), !pp.call.candidate !3
  ret void
}

define void @dispatch_void(ptr %target, ptr %out, i32 %x) {
  call void %target(ptr nonnull align 4 %out, i32 %x)
  ret void
}

define void @handler_void(ptr nonnull align 4 %out, i32 %x) {
  store i32 %x, ptr %out, align 4
  ret void
}

; GUARD-LABEL: define void @update(
; GUARD: icmp eq ptr %target, @handler_void
; GUARD: call void @handler_void(ptr nonnull align 4 %out, i32 %x)
; GUARD: call void %target(ptr nonnull align 4 %out, i32 %x)
; GUARD-NOT: phi
; GUARD-NOT: icmp eq ptr
; GUARD: ret void
; OFF-LABEL: define void @update(
; OFF: call void @dispatch_void(ptr %target, ptr %out, i32 %x)
 define void @update(ptr %target, ptr %out, i32 %x) {
  call void @dispatch_void(ptr %target, ptr %out, i32 %x), !pp.call.candidate !4
  ret void
}

; BOUND: attributes #[[NOINLINE]] = { noinline }

!0 = !{!"handler"}
!1 = !{!"missing_handler"}
!2 = !{!"external_handler"}
!3 = !{!"handler_sret"}
!4 = !{!"handler_void"}
