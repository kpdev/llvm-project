#include "pp-cross-dso-protected.h"
#include <stdio.h>

void VisitFigure<struct Figure.Circle *f>() {
  printf("circle\n");
}
