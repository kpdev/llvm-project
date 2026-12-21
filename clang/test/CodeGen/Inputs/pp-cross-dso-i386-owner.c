#include "pp-cross-dso-i386.h"

void VisitFigure<struct Figure *f>() {
  (void)f;
  pp_record(0);
}

void VisitFigure<struct Figure.Rectangle *f>() {
  (void)f;
  pp_record(1);
}
