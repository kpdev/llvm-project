#include "pp-cross-dso.h"
#include <stdio.h>

struct Circle { int radius; };
Figure + < struct Circle; >;

void VisitFigure<struct Figure.Circle *f>() {
  printf("circle\\n");
}
