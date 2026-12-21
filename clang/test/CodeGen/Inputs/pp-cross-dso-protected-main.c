#include "pp-cross-dso-protected.h"

int main(void) {
  struct Figure.Circle circle;
  struct Figure figure;

  VisitFigure<&circle>();
  VisitFigure<&figure>();
  return 0;
}
