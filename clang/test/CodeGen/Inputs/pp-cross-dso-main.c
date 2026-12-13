#include "pp-cross-dso.h"

struct Circle { int radius; };
Figure + < struct Circle; >;

int main(void) {
  struct Figure.Circle circle;
  struct Figure.Rectangle rectangle;
  struct Figure figure;

  VisitFigure<&circle>();
  VisitFigure<&rectangle>();
  VisitFigure<&figure>();
  return 0;
}
