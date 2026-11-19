// RUN: %clang_cc1 -O1 -emit-llvm -o - %s | FileCheck %s

struct Operand {};
int operator+(Operand, Operand);

// Guarded PP dispatch must leave ordinary non-identifier callees alone.
// CHECK-LABEL: define{{.*}} i32 @_Z3add7Operand(
// CHECK: call{{.*}} i32 @_Zpl7OperandS_(
int add(Operand a) { return a + a; }
