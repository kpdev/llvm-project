#pragma once

struct Rectangle { int width; };
struct Figure { int color; } < struct Rectangle; >;

void pp_record(int value);
void VisitFigure<struct Figure *f>();
