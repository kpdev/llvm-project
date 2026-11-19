typedef struct Payload { int value; } Payload;
typedef struct Family { int common; } case {
  first: Payload;
  second: Payload;
} Family;

int Compute<Family *a, Family *b>(int extra);
int Compute<Family.first *a, Family.second *b>(int extra) {
  return a->first.value + b->second.value + extra;
}
