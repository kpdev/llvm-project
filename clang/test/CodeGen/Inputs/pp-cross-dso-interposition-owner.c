#include "pp-cross-dso-interposition.h"
#include <stdio.h>

void VisitFigure<struct Figure *f>() {
  printf("default\n");
}
