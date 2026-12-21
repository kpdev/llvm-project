#include "pp-cross-dso-protected.h"
#include <stdio.h>

__attribute__((visibility("protected")))
void VisitFigure<struct Figure *f>() {
  printf("protected-default\n");
}
