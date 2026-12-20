// RUN: %clang -fno-pic -no-pie -fuse-ld=lld %s -o %t.out && %t.out | FileCheck %s -check-prefix=CHECK-RT

#include <stdio.h>

typedef struct Circle { int radius; } Circle;
struct Figure { int color; } < struct Circle; >;

struct Figure.Circle global_figures[2][2];

struct FigureArrayHolder {
  struct Figure.Circle figures[2][2];
} <>;

struct FigureArrayHolder global_holder;

void VisitFigure<struct Figure *f>() {
  printf("default\n");
}

void VisitFigure<struct Figure.Circle *f>() {
  printf("circle\n");
}

int main(void) {
  struct Figure.Circle local_figures[2][2];
  struct FigureArrayHolder local_holder;

  // Every element of a global multidimensional array must carry its
  // specialization tag.
  // CHECK-RT: circle
  VisitFigure<&global_figures[0][0]>();
  // CHECK-RT: circle
  VisitFigure<&global_figures[0][1]>();
  // CHECK-RT: circle
  VisitFigure<&global_figures[1][0]>();
  // CHECK-RT: circle
  VisitFigure<&global_figures[1][1]>();

  // Every element of a local multidimensional array must be initialized too.
  // CHECK-RT: circle
  VisitFigure<&local_figures[0][0]>();
  // CHECK-RT: circle
  VisitFigure<&local_figures[0][1]>();
  // CHECK-RT: circle
  VisitFigure<&local_figures[1][0]>();
  // CHECK-RT: circle
  VisitFigure<&local_figures[1][1]>();

  // Exercise arrays nested inside a global PPC record.
  // CHECK-RT: circle
  VisitFigure<&global_holder.figures[0][0]>();
  // CHECK-RT: circle
  VisitFigure<&global_holder.figures[0][1]>();
  // CHECK-RT: circle
  VisitFigure<&global_holder.figures[1][0]>();
  // CHECK-RT: circle
  VisitFigure<&global_holder.figures[1][1]>();

  // Exercise arrays nested inside a local PPC record.
  // CHECK-RT: circle
  VisitFigure<&local_holder.figures[0][0]>();
  // CHECK-RT: circle
  VisitFigure<&local_holder.figures[0][1]>();
  // CHECK-RT: circle
  VisitFigure<&local_holder.figures[1][0]>();
  // CHECK-RT: circle
  VisitFigure<&local_holder.figures[1][1]>();

  return 0;
}
