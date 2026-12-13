// RUN: %clang -no-pie -fuse-ld=lld %s -o %t.out && %t.out | FileCheck %s -check-prefix=CHECK-RT

#include <stdio.h>

typedef struct Circle { int radius; } Circle;
struct Figure { int color; } < struct Circle; >;

struct Figure.Circle global_figures[2][2];

struct FigureArrayHolder {
  struct Figure.Circle figures[2][2];
} <>;

struct FigureArrayHolder global_holder;

void VisitFigure<struct Figure *f>() {
  printf("default\\n");
}

void VisitFigure<struct Figure.Circle *f>() {
  printf("circle\\n");
}

int main(void) {
  struct Figure.Circle local_figures[2][2];
  struct FigureArrayHolder local_holder;

  // Global arrays, including multidimensional arrays.
  // CHECK-RT: global[0][0] tag = 1
  printf("global[0][0] tag = %d\\n",
         global_figures[0][0].__pp_specialization_type);
  // CHECK-RT: global[1][1] tag = 1
  printf("global[1][1] tag = %d\\n",
         global_figures[1][1].__pp_specialization_type);

  // Local arrays, including multidimensional arrays.
  // CHECK-RT: local[0][0] tag = 1
  printf("local[0][0] tag = %d\\n",
         local_figures[0][0].__pp_specialization_type);
  // CHECK-RT: local[1][1] tag = 1
  printf("local[1][1] tag = %d\\n",
         local_figures[1][1].__pp_specialization_type);

  // Arrays nested inside both global and local PPC records.
  // CHECK-RT: global_holder[0][0] tag = 1
  printf("global_holder[0][0] tag = %d\\n",
         global_holder.figures[0][0].__pp_specialization_type);
  // CHECK-RT: global_holder[1][1] tag = 1
  printf("global_holder[1][1] tag = %d\\n",
         global_holder.figures[1][1].__pp_specialization_type);
  // CHECK-RT: local_holder[0][0] tag = 1
  printf("local_holder[0][0] tag = %d\\n",
         local_holder.figures[0][0].__pp_specialization_type);
  // CHECK-RT: local_holder[1][1] tag = 1
  printf("local_holder[1][1] tag = %d\\n",
         local_holder.figures[1][1].__pp_specialization_type);

  // Dispatch must observe the tags initialized for array elements.
  // CHECK-RT: circle
  VisitFigure<&local_figures[1][0]>();
  // CHECK-RT: circle
  VisitFigure<&global_figures[0][1]>();
  // CHECK-RT: circle
  VisitFigure<&local_holder.figures[1][1]>();
  // CHECK-RT: circle
  VisitFigure<&global_holder.figures[0][1]>();

  return 0;
}
