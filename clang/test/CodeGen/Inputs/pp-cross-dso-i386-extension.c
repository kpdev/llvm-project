#include "pp-cross-dso-i386.h"

struct Circle { int radius; };
Figure + < struct Circle; >;

void VisitFigure<struct Figure.Circle *f>() {
  (void)f;
  pp_record(2);
}
