#pragma once

struct Circle { int r; };
struct Figure { int color; } < struct Circle; >;

void VisitFigure<struct Figure *f>(int x);
