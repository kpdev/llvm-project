#include "pp-cross-dso-abi-good.h"
#include <stdio.h>

void VisitFigure<struct Figure *f>() {
  printf("default\n");
}
