#include "pp-cross-dso-sig-bad.h"
#include <stdio.h>

void VisitFigure<struct Figure.Circle *f>(long long x) {
  printf("circle %lld\n", x);
}
