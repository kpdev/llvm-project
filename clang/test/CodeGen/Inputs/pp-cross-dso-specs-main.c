#include "pp-cross-dso-specs.h"
#include <stdio.h>

struct Triangle { int a, b, c; };
Figure + < struct Triangle; >;

void *ext_make_circle(void);
int ext_spec_size(void);
long long ext_spec_tag(int index);

int main(void) {
  long long base_tag =
      ((struct Figure *)create_spec(Figure))->__pp_specialization_type;
  long long rect_tag =
      ((struct Figure *)create_spec(Figure.Rectangle))->__pp_specialization_type;
  long long circle_tag =
      ((struct Figure *)ext_make_circle())->__pp_specialization_type;
  long long triangle_tag =
      ((struct Figure *)create_spec(Figure.Triangle))->__pp_specialization_type;

  int count = get_spec_size(Figure);
  printf("count=%d ext_count=%d\n", count, ext_spec_size());

  int sorted = 1;
  int extmatch = 1;
  int seen_base = 0;
  int seen_rect = 0;
  int seen_circle = 0;
  int seen_triangle = 0;
  long long previous = -1;

  for (int i = 0; i < count; ++i) {
    struct Figure *spec = get_spec_ptr(Figure, i);
    long long tag = spec ? spec->__pp_specialization_type : -1;
    if (ext_spec_tag(i) != tag)
      extmatch = 0;
    if (i == 0 ? tag != base_tag : tag <= previous)
      sorted = 0;
    previous = tag;
    if (tag == base_tag)
      seen_base = 1;
    if (tag == rect_tag)
      seen_rect = 1;
    if (tag == circle_tag)
      seen_circle = 1;
    if (tag == triangle_tag)
      seen_triangle = 1;
  }

  printf("sorted=%d extmatch=%d seen=%d%d%d%d\n", sorted, extmatch,
         seen_base, seen_rect, seen_circle, seen_triangle);
  printf("oob=%d neg=%d\n", get_spec_ptr(Figure, count) == 0,
         get_spec_ptr(Figure, -1) == 0);
  return 0;
}
