#pragma once

struct Circle { int r; };
struct Rectangle { int w, h; };
struct Figure { int color; } < struct Circle; struct Rectangle; >;

__attribute__((visibility("protected")))
void VisitFigure<struct Figure *f>();
