#include "pp-cross-dso-mm.h"
#include <stdio.h>

void PrintPair<struct Figure.Circle *a, struct Figure.Circle *b>() {
  printf("circle-circle\n");
}

void PrintPair<struct Figure.Circle *a, struct Figure.Rectangle *b>() {
  printf("circle-rectangle\n");
}
