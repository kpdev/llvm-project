// RUN: %clang -fPIC -S -emit-llvm %s -o - | FileCheck %s

// Formal canonical specialization names use dot-separated qualified
// components, omit repeated nested tail type names, and render pointer
// component suffixes as '*'.

struct Circle { int r; };
struct Rectangle { int w, h; };
struct Figure { int color; } < struct Circle; struct Rectangle; >;

struct SimpleRectangle { int x; };
struct SimpleFigure { int y; } < rect: SimpleRectangle; >;
struct TopFigure { int z; } < simple: SimpleFigure; >;

void VisitFigure<struct Figure.Circle *f>() {}
void VisitTop<struct TopFigure.simple.rect *f>() {}

// CHECK-DAG: c"Figure\00"
// CHECK-DAG: c"Figure.Circle\00"
// CHECK-DAG: c"Figure.Rectangle\00"
// CHECK-DAG: c"TopFigure\00"
// CHECK-DAG: c"TopFigure.simple\00"
// CHECK-DAG: c"TopFigure.simple.rect\00"
