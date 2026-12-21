#include "pp-cross-dso-specs.h"

struct Circle { int r; };
Figure + < struct Circle; >;

void *ext_make_circle(void) {
  return create_spec(Figure.Circle);
}

int ext_spec_size(void) {
  return get_spec_size(Figure);
}

long long ext_spec_tag(int index) {
  struct Figure *spec = get_spec_ptr(Figure, index);
  return spec ? spec->__pp_specialization_type : -1;
}
