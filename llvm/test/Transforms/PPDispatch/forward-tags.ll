; RUN: opt -passes=pp-dispatch -pp-guarded-dispatch=false -S -verify-each %s | FileCheck %s --check-prefix=FORWARD --implicit-check-not='!pp.call.candidate' --implicit-check-not='icmp eq ptr'
; RUN: opt -passes='pp-dispatch,pp-dispatch' -pp-guarded-dispatch=false -S -verify-each %s | FileCheck %s --check-prefix=FORWARD --implicit-check-not='!pp.call.candidate' --implicit-check-not='icmp eq ptr'
; RUN: opt -passes=pp-dispatch -pp-forward-tags=false -S -verify-each %s | FileCheck %s --check-prefix=OFF --implicit-check-not='!pp.call.candidate'
; RUN: opt -passes=pp-dispatch -pp-guarded-dispatch=false -pp-forward-tags=false -S -verify-each %s | FileCheck %s --check-prefix=OFF --implicit-check-not='!pp.call.candidate'
; RUN: opt -passes=pp-dispatch -pp-guarded-dispatch=false -pass-remarks=pp-dispatch -pass-remarks-missed=pp-dispatch -disable-output %s 2>&1 | FileCheck %s --check-prefix=REMARK
;
; An empty candidate represents a partial tuple. Inline to reuse actual stores,
; but keep the dynamic coordinate and table lookup, never a guessed direct call.
;
; Forwarding diagnostics must distinguish a proven store from a clobber and
; from an ambiguous predecessor. Caller traversal order is unspecified.
; REMARK-DAG: remark: {{.*}}forwarded a stored value to a PP tag load
; REMARK-DAG: remark: {{.*}}intervening write may clobber the tag
; REMARK-DAG: remark: {{.*}}tag search stopped at a control-flow merge

%Family = type { i32, i32, i32 }
%Concrete = type { %Family }
@tag = external global i32
@table = external global [256 x ptr]
@observed = global i32 0

declare void @mutate(ptr)

define i32 @dispatch(ptr %a, ptr %b) {
  %local.addr = getelementptr inbounds %Family, ptr %a, i32 0, i32 1
  %local.tag = load i32, ptr %local.addr, align 4, !pp.dispatch.tag !1
  %dynamic.addr = getelementptr inbounds %Family, ptr %b, i32 0, i32 1
  %dynamic.tag = load i32, ptr %dynamic.addr, align 4, !pp.dispatch.tag !1
  %index = add i32 %local.tag, %dynamic.tag
  %slot = getelementptr inbounds [256 x ptr], ptr @table, i32 0, i32 %index
  %target = load ptr, ptr %slot, align 8
  %result = call i32 %target()
  ret i32 %result
}

; The initialization address deliberately goes through nested zero GEPs.
; A payload store does not clobber the tag field.
; FORWARD-LABEL: define i32 @local(
; FORWARD: %initial = load i32, ptr @tag
; FORWARD: store i32 %initial, ptr
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: %dynamic.tag{{[^ ]*}} = load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: add i32 %initial, %dynamic.tag{{[^ ,]*}}
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: call i32 %target{{[^ (]*}}()
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: ret i32
; OFF-LABEL: define i32 @local(
; OFF: %head = getelementptr inbounds %Concrete, ptr %a, i32 0, i32 0
; OFF: %nested = getelementptr inbounds %Family, ptr %head, i32 0
; OFF: call i32 @dispatch(ptr %a, ptr %dynamic)
; OFF-NEXT: ret i32
 define i32 @local(ptr %dynamic) {
  %a = alloca %Concrete, align 8
  %head = getelementptr inbounds %Concrete, ptr %a, i32 0, i32 0
  %nested = getelementptr inbounds %Family, ptr %head, i32 0
  %init.addr = getelementptr inbounds %Family, ptr %nested, i32 0, i32 1
  %initial = load i32, ptr @tag, align 4
  store i32 %initial, ptr %init.addr, align 4
  %payload = getelementptr inbounds %Family, ptr %a, i32 0, i32 2
  store i32 42, ptr %payload, align 4
  %result = call i32 @dispatch(ptr %a, ptr %dynamic), !pp.call.candidate !0
  ret i32 %result
}

; Follow a unique predecessor, including an unrelated volatile global store.
; FORWARD-LABEL: define i32 @chain(
; FORWARD: %initial = load i32, ptr @tag
; FORWARD: br i1 %take
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: %dynamic.tag{{[^ ]*}} = load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: add i32 %initial, %dynamic.tag{{[^ ,]*}}
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: call i32 %target{{[^ (]*}}()
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: ret i32
; OFF-LABEL: define i32 @chain(
; OFF: call i32 @dispatch(ptr %a, ptr %dynamic)
; OFF-NEXT: ret i32
 define i32 @chain(ptr %dynamic, i1 %take) {
entry:
  %a = alloca %Family, align 8
  %addr = getelementptr inbounds %Family, ptr %a, i32 0, i32 1
  %initial = load i32, ptr @tag, align 4
  store i32 %initial, ptr %addr, align 4
  br i1 %take, label %next, label %exit
next:
  store volatile i32 1, ptr @observed, align 4
  br label %invoke
invoke:
  %result = call i32 @dispatch(ptr %a, ptr %dynamic), !pp.call.candidate !0
  ret i32 %result
exit:
  ret i32 0
}

; An escaping object may be retagged by an opaque call.
; FORWARD-LABEL: define i32 @clobbered(
; FORWARD: call void @mutate(ptr %a)
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: %local.tag{{[^ ]*}} = load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: %dynamic.tag{{[^ ]*}} = load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: add i32 %local.tag{{[^ ,]*}}, %dynamic.tag{{[^ ,]*}}
; FORWARD: call i32 %target{{[^ (]*}}()
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: ret i32
; OFF-LABEL: define i32 @clobbered(
; OFF: call i32 @dispatch(ptr %a, ptr %dynamic)
; OFF-NEXT: ret i32
 define i32 @clobbered(ptr %dynamic) {
  %a = alloca %Family, align 8
  %addr = getelementptr inbounds %Family, ptr %a, i32 0, i32 1
  store i32 1, ptr %addr, align 4
  call void @mutate(ptr %a)
  %result = call i32 @dispatch(ptr %a, ptr %dynamic), !pp.call.candidate !0
  ret i32 %result
}

; Do not pick one predecessor's store at a join, or manufacture a PHI.
; FORWARD-LABEL: define i32 @joined(
; FORWARD: br i1 %change
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: %local.tag{{[^ ]*}} = load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: %dynamic.tag{{[^ ]*}} = load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: add i32 %local.tag{{[^ ,]*}}, %dynamic.tag{{[^ ,]*}}
; FORWARD: call i32 %target{{[^ (]*}}()
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: ret i32
; OFF-LABEL: define i32 @joined(
; OFF: call i32 @dispatch(ptr %a, ptr %dynamic)
; OFF-NEXT: ret i32
 define i32 @joined(ptr %dynamic, i1 %change) {
entry:
  %a = alloca %Family, align 8
  %addr = getelementptr inbounds %Family, ptr %a, i32 0, i32 1
  store i32 1, ptr %addr, align 4
  br i1 %change, label %retag, label %join
retag:
  store i32 2, ptr %addr, align 4
  br label %join
join:
  %result = call i32 @dispatch(ptr %a, ptr %dynamic), !pp.call.candidate !0
  ret i32 %result
}

; A pointer's static specialization gives no evidence about its current tag.
; FORWARD-LABEL: define i32 @pointer_only(
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: %local.tag{{[^ ]*}} = load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: %dynamic.tag{{[^ ]*}} = load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: add i32 %local.tag{{[^ ,]*}}, %dynamic.tag{{[^ ,]*}}
; FORWARD: call i32 %target{{[^ (]*}}()
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: ret i32
; OFF-LABEL: define i32 @pointer_only(
; OFF: call i32 @dispatch(ptr %a, ptr %dynamic)
; OFF-NEXT: ret i32
 define i32 @pointer_only(ptr %a, ptr %dynamic) {
  %result = call i32 @dispatch(ptr %a, ptr %dynamic), !pp.call.candidate !0
  ret i32 %result
}

; Equal-sized integer/float accesses must never cause an ill-typed RAUW.
; FindAvailableLoadedValue returns the float store operand; do not RAUW i32.
; FORWARD-LABEL: define i32 @different_store_type(
; FORWARD: store float %tag, ptr %addr
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: %local.tag{{[^ ]*}} = load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: %dynamic.tag{{[^ ]*}} = load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: add i32 %local.tag{{[^ ,]*}}, %dynamic.tag{{[^ ,]*}}
; FORWARD: call i32 %target{{[^ (]*}}()
; FORWARD-NOT: load i32, ptr {{.*}}!pp.dispatch.tag
; FORWARD: ret i32
; OFF-LABEL: define i32 @different_store_type(
; OFF: call i32 @dispatch(ptr %a, ptr %dynamic)
; OFF-NEXT: ret i32
 define i32 @different_store_type(ptr %dynamic, float %tag) {
  %a = alloca %Family, align 8
  %addr = getelementptr inbounds %Family, ptr %a, i32 0, i32 1
  store float %tag, ptr %addr, align 4
  %result = call i32 @dispatch(ptr %a, ptr %dynamic), !pp.call.candidate !0
  ret i32 %result
}

!0 = !{!""}
!1 = !{}
