#include "pp-cross-dso-mm.h"

int main(void) {
  struct Figure.Circle circle;
  struct Figure.Rectangle rectangle;
  struct Figure figure;

  PrintPair<&circle, &circle>();
  PrintPair<&circle, &rectangle>();
  PrintPair<&rectangle, &circle>();
  PrintPair<&rectangle, &rectangle>();
  PrintPair<&figure, &circle>();
  PrintPair<&circle, &figure>();
  return 0;
}
