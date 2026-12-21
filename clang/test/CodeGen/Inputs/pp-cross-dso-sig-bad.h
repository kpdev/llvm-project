#pragma once

// Same multimethod name and dispatch arity as pp-cross-dso-sig-good.h, but a
// different non-dispatch parameter type: the ABI signature fingerprint must
// distinguish the two declarations.
struct Circle { int r; };
struct Figure { int color; } < struct Circle; >;

void VisitFigure<struct Figure *f>(long long x);
