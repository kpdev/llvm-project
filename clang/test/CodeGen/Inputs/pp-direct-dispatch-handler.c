typedef struct Payload { int value; } Payload;
typedef struct Family { int common; } case {
  first: Payload;
  second: Payload;
} Family;

int Select<Family *a, Family *b>();
int Select<Family.second *a, Family.second *b>() { return 22; }

__attribute__((noinline)) void retag_second(Family *p, int change) {
  if (change)
    init_spec(Family.second, p);
}
