// RUN: %clang -O2 -fno-pic -S -emit-llvm -Xclang -disable-llvm-passes -fno-discard-value-names %s -o - | FileCheck %s
// RUN: %clang -O0 -fno-pic -no-pie -fuse-ld=lld %s -o %t.o0 && %t.o0
// RUN: %clang -O2 -fno-pic -no-pie -fuse-ld=lld %s -o %t.static && %t.static
// RUN: %clang -O2 -fPIC -pie -fuse-ld=lld %s -o %t.pic && %t.pic

struct Circle { int radius; };
struct Figure { int color; } < struct Circle; >;

int visit<struct Figure *f>() { return 0; }
int visit<struct Figure.Circle *f>() { return 1; }

// A generalization holding an array of specializations: the tag walk must
// reach one record level down and any number of array levels.
struct FigureHolder {
  struct Figure.Circle figures[2][2];
} <>;

// Returns an object whose runtime tag (Figure) differs from its declared one.
struct Figure.Circle make_figure(void) {
  struct Figure.Circle r = {{4}, {9}};
  init_spec(Figure, &r);
  return r;
}

// Clang may use a literal LLVM struct with explicit padding for this initializer.
struct Figure.Circle global = {0};

// A file-scope compound literal is a global; its declared tag is baked into
// the static initializer.
struct Figure.Circle *file_scope_cl = &(struct Figure.Circle){0};

int main(void) {
  // CHECK-LABEL: define {{.*}}i32 @main(
  // CHECK: call void @llvm.lifetime.start{{.*}}ptr %local)
  // CHECK: store i64 {{ptrtoint \(ptr @__pp_tagval___pp_struct_Figure__Circle to i64\)|[0-9]+}}
  // CHECK: call void @llvm.lifetime.start{{.*}}ptr %zero)
  // CHECK: call void @llvm.memset{{.*}}%zero,
  // CHECK: store i64 {{ptrtoint \(ptr @__pp_tagval___pp_struct_Figure__Circle to i64\)|[0-9]+}}
  struct Figure.Circle local;
  struct Figure.Circle zero = {0};
  struct Figure base;
  if (!visit<&local>() || !visit<&zero>() || visit<&base>())
    return 1;

  static struct Figure.Circle saved = {0};
  if (!visit<&global>() || !visit<&saved>())
    return 2;

  // Each execution of the declaration starts with the declared tag.
  for (int i = 0; i < 2; ++i) {
    struct Figure.Circle item;
    if (!visit<&item>())
      return 3;
    init_spec(Figure, &item);
  }

  // Preserve a copied object's runtime tag, including in a partially
  // initialized array. The other elements still need their declared tag.
  struct Figure.Circle source = {{7}, {11}};
  init_spec(Figure, &source);
  struct Figure.Circle copy = source;
  struct Figure.Circle grid[2][2] = {{source, {0}}};
  if (visit<&copy>() || visit<&grid[0][0]>() || copy.color != 7)
    return 4;
  if (!visit<&grid[0][1]>() || !visit<&grid[1][0]>() || !visit<&grid[1][1]>())
    return 5;

  // A fresh block-scope compound literal is a new object: its declared tag
  // goes in after the zero fill.
  // CHECK: call void @llvm.memset{{.*}}compoundliteral
  // CHECK: store i64 {{ptrtoint \(ptr @__pp_tagval___pp_struct_Figure__Circle to i64\)|[0-9]+}}
  if (!visit<&(struct Figure.Circle){0}>())
    return 6;

  // File-scope compound literals get the same global treatment.
  if (!visit<file_scope_cl>())
    return 7;

  // Copy-like aggregate expressions preserve the source's runtime tag: a
  // dereference, a function result and a conditional operand.
  struct Figure.Circle via_ptr = *&source;
  struct Figure.Circle via_call = make_figure();
  volatile int pick = 1;
  struct Figure.Circle via_cond = pick ? (struct Figure.Circle){0} : source;
  volatile int pick0 = 0;
  struct Figure.Circle via_cond0 = pick0 ? (struct Figure.Circle){0} : source;
  if (visit<&via_ptr>() || visit<&via_call>() || visit<&via_cond0>())
    return 8;
  // The conditional branch that produced the fresh object carries its tag.
  if (!visit<&via_cond>())
    return 9;

  // Nested record and array levels: a copied element keeps the runtime tag,
  // fresh and omitted (filler) elements get the declared one.
  struct FigureHolder holder = {{{source, {0}}}};
  if (visit<&holder.figures[0][0]>())
    return 10;
  if (!visit<&holder.figures[0][1]>() || !visit<&holder.figures[1][0]>() ||
      !visit<&holder.figures[1][1]>())
    return 11;
  return 0;
}
