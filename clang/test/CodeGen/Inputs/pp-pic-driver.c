// Executable-side caller for the shared-library PPC PIC regression. Keep a
// specialized global in the PIE as well: its static tag initializer must be
// resolved correctly by the dynamic loader.
#include "pp-linked-figure.h"
#include <stdio.h>

void pp_pic_run_dispatch(void);

struct Figure.Circle pp_pic_executable_global;

int main() {
  pp_pic_run_dispatch();
  printf("PIE global tag: %d\n",
         (int)pp_pic_executable_global.__pp_specialization_type);
  return pp_pic_executable_global.__pp_specialization_type != 1;
}
