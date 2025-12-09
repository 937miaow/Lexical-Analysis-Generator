// expression coverage: relational, logical-like patterns, float literals
int main() {
  float f = 1.0;
  real r = f * 2.5 / 5.0 + 3.0 - 4.0;
  int cmp = (r >= f) ? 1 : 0; // '?' ':' are not in grammar; this will test rejection
  // valid ops only below
  cmp = (r >= f);
  cmp = (r <= f);
  cmp = (r == f);
  cmp = (r != f);
  return cmp;
}
