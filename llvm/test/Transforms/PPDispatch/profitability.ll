; RUN: opt -passes=pp-dispatch -S -verify-each %s | FileCheck %s --check-prefix=DEFAULT --implicit-check-not='!pp.call.candidate'
; RUN: opt -passes=pp-dispatch -pp-forward-tags=false -S -verify-each %s | FileCheck %s --check-prefix=NOFORWARD --implicit-check-not='!pp.call.candidate'
; RUN: opt -passes=pp-dispatch -inline-threshold=10000 -S -verify-each %s | FileCheck %s --check-prefix=HIGH
; RUN: opt -passes=pp-dispatch -inline-threshold=0 -S -verify-each %s | FileCheck %s --check-prefix=LOW
; RUN: opt -passes=pp-dispatch -pass-remarks=pp-dispatch -pass-remarks-missed=pp-dispatch -pass-remarks-output=%t.yaml -disable-output %s 2>&1 | FileCheck %s --check-prefix=REMARK
; RUN: FileCheck %s --check-prefix=YAML < %t.yaml
;
; An explicit candidate is only a hint: the table target still needs a guard.
; Conversely, a guard is only useful when LLVM would inline its direct edge.
; Opaque calls keep costs positive, without target-dependent arithmetic folding
; or loop discounts. The expensive bodies exceed both normal inline thresholds;
; the custom threshold deliberately admits both dispatcher and handler.

declare void @opaque()

define i32 @dispatch(ptr %target, i32 %x) {
  %result = call i32 %target(i32 %x)
  ret i32 %result
}

define i32 @tiny_handler(i32 %x) {
  %result = add i32 %x, 1
  ret i32 %result
}

define i32 @expensive_dispatch(ptr %target, i32 %x) {
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  %result = call i32 %target(i32 %x)
  ret i32 %result
}

define i32 @expensive_handler(i32 %x) {
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  call void @opaque()
  ret i32 %x
}

define i32 @noinline_handler(i32 %x) noinline {
  ret i32 %x
}

define weak i32 @weak_handler(i32 %x) {
  ret i32 %x
}

; DEFAULT-LABEL: define i32 @profitable(
; DEFAULT-NOT: call i32 @dispatch
; DEFAULT: icmp eq ptr %target, @tiny_handler
; DEFAULT: call i32 @tiny_handler(i32 %x)
; DEFAULT: call i32 %target(i32 %x)
; DEFAULT: ret i32
; NOFORWARD-LABEL: define i32 @profitable(
; NOFORWARD: icmp eq ptr %target, @tiny_handler
; NOFORWARD: call i32 @tiny_handler(i32 %x)
; NOFORWARD: call i32 %target(i32 %x)
; NOFORWARD: ret i32
; HIGH-LABEL: define i32 @profitable(
; HIGH: icmp eq ptr %target, @tiny_handler
; HIGH: ret i32
; REMARK: remark: {{.*}}inlined PP dispatcher dispatch
; REMARK: remark: {{.*}}guarded PP call to inlineable handler tiny_handler
; YAML: --- !Passed
; LOW-LABEL: define i32 @costly_dispatcher(
; LOW-NOT: icmp eq ptr
; LOW: call i32 @expensive_dispatch(ptr %target, i32 %x)
; LOW-NEXT: ret i32
; YAML-NEXT: Pass: pp-dispatch
; YAML-NEXT: Name: DispatcherInlined
; YAML: Function: profitable
; YAML: - Callee: dispatch
; YAML: --- !Passed
; YAML-NEXT: Pass: pp-dispatch
; YAML-NEXT: Name: GuardedPromotion
; YAML: Function: profitable
; YAML: - Callee: tiny_handler
 define i32 @profitable(ptr %target, i32 %x) {
  %result = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !0
  ret i32 %result
}

; DEFAULT-LABEL: define i32 @costly_dispatcher(
; DEFAULT-NOT: icmp eq ptr
; DEFAULT: call i32 @expensive_dispatch(ptr %target, i32 %x)
; DEFAULT-NEXT: ret i32
; NOFORWARD-LABEL: define i32 @costly_dispatcher(
; NOFORWARD-NOT: icmp eq ptr
; NOFORWARD: call i32 @expensive_dispatch(ptr %target, i32 %x)
; NOFORWARD-NEXT: ret i32
; HIGH-LABEL: define i32 @costly_dispatcher(
; HIGH-NOT: call i32 @expensive_dispatch
; HIGH: call void @opaque()
; HIGH: icmp eq ptr %target, @tiny_handler
; HIGH: ret i32
; REMARK: remark: {{.*}}inline cost {{[0-9]+}} exceeds threshold {{[0-9]+}}
; YAML: --- !Missed
; YAML-NEXT: Pass: pp-dispatch
; YAML-NEXT: Name: DispatcherNotInlined
; YAML: Function: costly_dispatcher
; YAML: - Cost: '{{[0-9]+}}'
; YAML: - Threshold: '{{[0-9]+}}'
 define i32 @costly_dispatcher(ptr %target, i32 %x) {
  %result = call i32 @expensive_dispatch(ptr %target, i32 %x), !pp.call.candidate !0
  ret i32 %result
}

; Forwarding is independently useful even when handler promotion is rejected.
; Without forwarding, rejecting the handler must retain the dispatcher too.
; DEFAULT-LABEL: define i32 @costly_handler(
; DEFAULT-NOT: icmp eq ptr
; DEFAULT-NOT: call i32 @dispatch
; DEFAULT: call i32 %target(i32 %x)
; DEFAULT-NEXT: ret i32
; NOFORWARD-LABEL: define i32 @costly_handler(
; NOFORWARD-NOT: icmp eq ptr
; NOFORWARD: call i32 @dispatch(ptr %target, i32 %x)
; NOFORWARD-NEXT: ret i32
; HIGH-LABEL: define i32 @costly_handler(
; HIGH: icmp eq ptr %target, @expensive_handler
; HIGH: call i32 @expensive_handler(i32 %x)
; HIGH: call i32 %target(i32 %x)
; HIGH: ret i32
; REMARK: remark: {{.*}}inline cost {{[0-9]+}} exceeds threshold {{[0-9]+}}
; REMARK: remark: {{.*}}inlined PP dispatcher dispatch
; YAML: --- !Missed
; YAML-NEXT: Pass: pp-dispatch
; YAML-NEXT: Name: NotPromoted
; YAML: Function: costly_handler
; YAML: - Cost: '{{[0-9]+}}'
; YAML: - Threshold: '{{[0-9]+}}'
 define i32 @costly_handler(ptr %target, i32 %x) {
  %result = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !1
  ret i32 %result
}

; DEFAULT-LABEL: define i32 @forbidden_handler(
; DEFAULT-NOT: icmp eq ptr
; DEFAULT-NOT: call i32 @dispatch
; DEFAULT: call i32 %target(i32 %x)
; DEFAULT-NEXT: ret i32
; NOFORWARD-LABEL: define i32 @forbidden_handler(
; NOFORWARD-NOT: icmp eq ptr
; NOFORWARD: call i32 @dispatch(ptr %target, i32 %x)
; NOFORWARD-NEXT: ret i32
; REMARK: remark: {{.*}}noinline function attribute
; YAML: --- !Missed
; YAML-NEXT: Pass: pp-dispatch
; YAML-NEXT: Name: NotPromoted
; YAML: Function: forbidden_handler
; YAML: - Reason: noinline function attribute
 define i32 @forbidden_handler(ptr %target, i32 %x) {
  %result = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !2
  ret i32 %result
}

; DEFAULT-LABEL: define i32 @interposable_handler(
; DEFAULT-NOT: icmp eq ptr
; DEFAULT-NOT: call i32 @dispatch
; DEFAULT: call i32 %target(i32 %x)
; DEFAULT-NEXT: ret i32
; NOFORWARD-LABEL: define i32 @interposable_handler(
; NOFORWARD-NOT: icmp eq ptr
; NOFORWARD: call i32 @dispatch(ptr %target, i32 %x)
; NOFORWARD-NEXT: ret i32
; REMARK: remark: {{.*}}interposable
; YAML: --- !Missed
; YAML-NEXT: Pass: pp-dispatch
; YAML-NEXT: Name: NotPromoted
; YAML: Function: interposable_handler
; YAML: - Reason: interposable
 define i32 @interposable_handler(ptr %target, i32 %x) {
  %result = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !3
  ret i32 %result
}

; DEFAULT-LABEL: define i32 @size_caller(
; DEFAULT-NOT: icmp eq ptr
; DEFAULT: ret i32
; NOFORWARD-LABEL: define i32 @size_caller(
; NOFORWARD-NOT: icmp eq ptr
; NOFORWARD: call i32 @dispatch(ptr %target, i32 %x)
; NOFORWARD-NEXT: ret i32
; HIGH-LABEL: define i32 @size_caller(
; HIGH-NOT: icmp eq ptr
; HIGH: ret i32
; REMARK: remark: {{.*}}unprofiled guard in a size-optimized caller
; YAML: --- !Missed
; YAML-NEXT: Pass: pp-dispatch
; YAML-NEXT: Name: NotPromoted
; YAML: Function: size_caller
; YAML: - Reason: unprofiled guard in a size-optimized caller
 define i32 @size_caller(ptr %target, i32 %x) optsize {
  %result = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !0
  ret i32 %result
}

; DEFAULT-LABEL: define i32 @minsize_caller(
; DEFAULT-NOT: icmp eq ptr
; DEFAULT: ret i32
; NOFORWARD-LABEL: define i32 @minsize_caller(
; NOFORWARD-NOT: icmp eq ptr
; NOFORWARD: call i32 @dispatch(ptr %target, i32 %x)
; NOFORWARD-NEXT: ret i32
; HIGH-LABEL: define i32 @minsize_caller(
; HIGH-NOT: icmp eq ptr
; HIGH: ret i32
; REMARK: remark: {{.*}}unprofiled guard in a size-optimized caller
; YAML: --- !Missed
; YAML-NEXT: Pass: pp-dispatch
; YAML-NEXT: Name: NotPromoted
; YAML: Function: minsize_caller
; YAML: - Reason: unprofiled guard in a size-optimized caller
 define i32 @minsize_caller(ptr %target, i32 %x) minsize {
  %result = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !0
  ret i32 %result
}

; A matching candidate signature must not create a new direct recursive edge.
@runtime_target = external global ptr

; DEFAULT-LABEL: define i32 @self_candidate(
; DEFAULT-NOT: icmp eq ptr
; DEFAULT: call i32 %target(i32 %x)
; DEFAULT-NEXT: ret i32
; NOFORWARD-LABEL: define i32 @self_candidate(
; NOFORWARD-NOT: icmp eq ptr
; NOFORWARD: call i32 @dispatch(ptr %target, i32 %x)
; NOFORWARD-NEXT: ret i32
; REMARK: remark: {{.*}}recursive handler candidate
; YAML: --- !Missed
; YAML-NEXT: Pass: pp-dispatch
; YAML-NEXT: Name: NotPromoted
; YAML: Function: self_candidate
; YAML: - Reason: recursive handler candidate
define i32 @self_candidate(i32 %x) {
  %target = load ptr, ptr @runtime_target
  %result = call i32 @dispatch(ptr %target, i32 %x), !pp.call.candidate !4
  ret i32 %result
}

!0 = !{!"tiny_handler"}
!1 = !{!"expensive_handler"}
!2 = !{!"noinline_handler"}
!3 = !{!"weak_handler"}
!4 = !{!"self_candidate"}
