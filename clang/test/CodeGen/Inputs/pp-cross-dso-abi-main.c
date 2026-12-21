#include "pp-cross-dso-abi-good.h"

int main(void) {
  struct Figure.Circle circle;
  VisitFigure<&circle>();
  return 0;
}
