typedef struct Circle { int a; int b; } Circle;

struct Figure {
  int color;
} < struct Circle; >;

typedef struct Triangle { int c; } Triangle;

Figure + < struct Triangle; >;

// A generalization that itself nests PP records, to exercise multi-level
// specialization chains.
struct RectangleCover {
  struct Figure.Circle fc;
  struct Figure.Triangle ft;
  int r;
} <>;

Figure + < struct RectangleCover; >;
RectangleCover + < struct Triangle; >;

// A tagged specialization with an underlying pointer type.
struct PtrGen {
  int unused;
} < Ptr : Circle*; >;

int main(void) {
  struct Figure.Circle sp = {{1}, {5, 6}};
  struct Figure.Circle *sp_ptr = &sp;
  struct Figure.RectangleCover.Triangle nested = {{2}, {{0}}};
  struct PtrGen.Ptr ptr_obj;
  // Flip the runtime specialization tag of sp after construction.
  init_spec(Figure, &sp);
  return sp.color + nested.color + ptr_obj.unused; // Set break point at this line.
}
