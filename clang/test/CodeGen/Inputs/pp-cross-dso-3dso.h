#pragma once

struct Circle { int r; };
struct Rectangle { int w, h; };
struct Triangle { int a, b, c; };
struct Figure { int color; } < struct Circle; struct Rectangle; struct Triangle; >;

void VisitFigure<struct Figure *f>();
