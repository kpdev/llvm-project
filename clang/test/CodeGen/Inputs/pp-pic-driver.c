// Executable-side caller for the shared-library PPC PIC regression. Keep a
// specialized global in the PIE as well: its static tag initializer must be
// resolved correctly by the dynamic loader.
#include "pp-linked-figure.h"
#include <stdio.h>

void pp_pic_run_dispatch(void);

struct Figure.Circle pp_pic_executable_global;

// Give the PIE its own dispatch table and specialization metadata. This
// ensures the global's absolute tag symbol is defined by the executable,
// rather than accidentally relying on a symbol from the shared library.
void PPGlobalProbe<struct Figure* f>() {
  printf("PIE default handler\n");
}

void PPGlobalProbe<struct Figure.Circle *p>() {
  printf("PIE global tag: %d\n",
         (int)p->__pp_specialization_type);
}

int main() {
  pp_pic_run_dispatch();
  PPGlobalProbe<&pp_pic_executable_global>();
  return pp_pic_executable_global.__pp_specialization_type != 1;
}
