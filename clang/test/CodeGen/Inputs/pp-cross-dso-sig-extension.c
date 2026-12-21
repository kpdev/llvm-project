#include "pp-cross-dso-sig-bad.h"
#include <stdio.h>

void VisitFigure<struct Figure.Circle *f>(long x) {
  printf("circle %ld\n", x);
}
