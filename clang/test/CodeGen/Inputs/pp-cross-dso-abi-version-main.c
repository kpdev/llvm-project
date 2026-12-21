#include "pp-cross-dso-abi-good.h"

// Bypass compiler-generated registration and invoke the owner's exported
// handler registration entry point with a stale metadata ABI version (1).
extern void call_bad_register(void *handler, long long tag,
                              long long signature, int version)
    __asm__("__pp_register_handler_v2___pp_mm_1_VisitFigure");

int main(void) {
  call_bad_register(0, 0, 0, 1);
  return 0;
}
