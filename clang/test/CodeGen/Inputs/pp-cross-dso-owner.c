#include "pp-cross-dso.h"
#include <stdio.h>

void VisitFigure<struct Figure *f>() {
  printf("default\\n");
}

void VisitFigure<struct Figure.Rectangle *f>() {
  printf("rectangle\\n");
}
