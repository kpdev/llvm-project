#include "pp-cross-dso.h"

void user_startup(void) __attribute__((constructor));
void user_startup(void) {}
