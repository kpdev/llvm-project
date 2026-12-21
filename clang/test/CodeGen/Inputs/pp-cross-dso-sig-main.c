#include "pp-cross-dso-sig-good.h"

int main(void) {
  struct Figure.Circle circle;
  VisitFigure<&circle>(7);
  return 0;
}
