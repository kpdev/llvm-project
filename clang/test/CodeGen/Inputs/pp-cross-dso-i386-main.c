#include "pp-cross-dso-i386.h"

struct Circle { int radius; };
Figure + < struct Circle; >;

typedef unsigned int size_t;

// Minimal freestanding runtime so the i386 test only needs the dynamic loader.
static unsigned long long heap[1024];
static size_t heap_used;

void *malloc(size_t size) {
  size = (size + 7u) & ~7u;
  if (size > sizeof(heap) - heap_used)
    return 0;
  void *result = (char *)heap + heap_used;
  heap_used += size;
  return result;
}

int strcmp(const char *lhs, const char *rhs) {
  while (*lhs && *lhs == *rhs) {
    ++lhs;
    ++rhs;
  }
  return (unsigned char)*lhs - (unsigned char)*rhs;
}

int fprintf(void *stream, const char *format, ...) {
  (void)stream;
  (void)format;
  return 0;
}

int fflush(void *stream) {
  (void)stream;
  return 0;
}

int fputs(const char *text, void *stream) {
  (void)text;
  (void)stream;
  return 0;
}

void *stdout;
void *stderr;

static __attribute__((noreturn)) void sys_exit(int status) {
  __asm__ __volatile__("int $0x80" : : "a"(1), "b"(status) : "memory");
  __builtin_unreachable();
}

__attribute__((noreturn)) void abort(void) { sys_exit(99); }
__attribute__((noreturn)) void exit(int status) { sys_exit(status); }

int pp_result;
void pp_record(int value) { pp_result = value; }

int main(void) {
  struct Figure.Circle circle;
  struct Figure.Rectangle rectangle;
  struct Figure figure;

  pp_result = -1;
  VisitFigure<&circle>();
  if (pp_result != 2)
    return 10;

  pp_result = -1;
  VisitFigure<&rectangle>();
  if (pp_result != 1)
    return 11;

  pp_result = -1;
  VisitFigure<&figure>();
  if (pp_result != 0)
    return 12;

  long long circle_tag = circle.__pp_specialization_type;
  long long rectangle_tag = rectangle.__pp_specialization_type;
  long long figure_tag = figure.__pp_specialization_type;
  if (figure_tag != 0 || circle_tag == 0 || rectangle_tag == 0 ||
      circle_tag == rectangle_tag)
    return 13;

  if (spec_index_cmp(&circle, &circle) != circle_tag)
    return 14;
  if (spec_index_cmp(&circle, &rectangle) != -1)
    return 15;

  int count = get_spec_size(Figure);
  if (count != 3)
    return 16;

  long long previous = -1;
  int seen_circle = 0;
  int seen_rectangle = 0;
  int seen_figure = 0;
  for (int i = 0; i < count; ++i) {
    struct Figure *spec = get_spec_ptr(Figure, i);
    if (!spec)
      return 17;
    long long tag = spec->__pp_specialization_type;
    if (tag <= previous)
      return 18;
    previous = tag;
    if (tag == circle_tag)
      seen_circle = 1;
    if (tag == rectangle_tag)
      seen_rectangle = 1;
    if (tag == figure_tag)
      seen_figure = 1;
  }
  if (!seen_circle || !seen_rectangle || !seen_figure)
    return 19;

  struct Figure *created = create_spec(Figure.Circle);
  if (!created)
    return 20;
  if (created->__pp_specialization_type != circle_tag)
    return 21;

  pp_result = -1;
  VisitFigure<created>();
  if (pp_result != 2)
    return 22;

  return 0;
}
