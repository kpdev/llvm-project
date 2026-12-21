#include "pp-cross-dso-mm.h"
#include <stdio.h>

void PrintPair<struct Figure *a, struct Figure *b>() {
  printf("default\n");
}
