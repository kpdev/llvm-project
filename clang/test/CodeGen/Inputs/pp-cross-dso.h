#pragma once

struct Rectangle { int width; };
struct Figure { int color; } < struct Rectangle; >;

void VisitFigure<struct Figure *f>();
