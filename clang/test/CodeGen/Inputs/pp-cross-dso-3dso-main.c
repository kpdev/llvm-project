#include "pp-cross-dso-3dso.h"

int main(void) {
  struct Figure.Circle circle;
  struct Figure.Rectangle rectangle;
  struct Figure.Triangle triangle;
  struct Figure figure;

  VisitFigure<&circle>();
  VisitFigure<&rectangle>();
  VisitFigure<&triangle>();
  VisitFigure<&figure>();
  return 0;
}
