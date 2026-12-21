#pragma once

struct Circle { int r; };
struct Rectangle { int w, h; };
struct Figure { int color; } < struct Circle; struct Rectangle; >;

void PrintPair<struct Figure *a, struct Figure *b>();
