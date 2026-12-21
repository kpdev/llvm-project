#include "pp-cross-dso-interposition.h"
#include <stdio.h>

void VisitFigure<struct Figure.Circle *f>() {
  printf("extension circle\n");
}

__attribute__((visibility("protected")))
void VisitFigure<struct Figure.Rectangle *f>() {
  printf("extension rectangle\n");
}
