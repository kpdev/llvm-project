#include "pp-cross-dso-3dso.h"
#include <stdio.h>

void VisitFigure<struct Figure.Circle *f>() {
  printf("circle\n");
}
