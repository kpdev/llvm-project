#pragma once

// Deliberately ABI-incompatible layout for the same canonical type name
// Figure.Circle: the specialization identity tag matches, but its layout
// fingerprint differs from the good header used by the executable/owner.
struct Circle { int r; int extra; };
struct Rectangle { int w, h; };
struct Figure { int color; } < struct Circle; struct Rectangle; >;

void VisitFigure<struct Figure *f>();
