#include "pp-cross-dso-mm.h"
#include <stdio.h>

void PrintPair<struct Figure.Rectangle *a, struct Figure.Circle *b>() {
  printf("rectangle-circle\n");
}

void PrintPair<struct Figure.Rectangle *a, struct Figure.Rectangle *b>() {
  printf("rectangle-rectangle\n");
}
