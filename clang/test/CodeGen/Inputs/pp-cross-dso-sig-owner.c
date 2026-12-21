#include "pp-cross-dso-sig-good.h"
#include <stdio.h>

void VisitFigure<struct Figure *f>(int x) {
  printf("default %d\n", x);
}
