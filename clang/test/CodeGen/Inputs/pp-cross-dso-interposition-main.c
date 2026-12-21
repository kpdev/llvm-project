#include "pp-cross-dso-interposition.h"

int main(void) {
  struct Figure.Circle circle;
  struct Figure.Rectangle rectangle;
  struct Figure figure;

  VisitFigure<&circle>();
  VisitFigure<&rectangle>();
  VisitFigure<&figure>();
  return 0;
}
