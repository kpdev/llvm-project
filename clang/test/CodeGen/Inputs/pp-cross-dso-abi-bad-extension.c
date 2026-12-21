#include "pp-cross-dso-abi-bad.h"
#include <stdio.h>

void VisitFigure<struct Figure.Circle *f>() {
  printf("circle\n");
}
