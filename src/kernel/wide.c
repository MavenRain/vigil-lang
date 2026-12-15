/* Base 2^32. A product plus an old digit and a carry is at most
   (B-1)^2 + (B-1) + (B-1) = B^2-1. All temporaries are unsigned. */
#include "kernel/kernel.h"

Wide number(uint64_t n) {
  Wide r = {{0}};
  r.w[0] = (uint32_t)n;
  r.w[1] = (uint32_t)(n >> 32);
  return r;
}

unsigned width(Wide n) {
  unsigned i = LIMBS;
  while (i > 1 && n.w[i-1] == 0) --i;
  return i;
}

int compare(Wide a, Wide b) {
  for (int i = LIMBS-1; i >= 0; --i) {
    if (a.w[i] != b.w[i]) return a.w[i] < b.w[i] ? -1 : 1;
  }
  return 0;
}

int plus(Wide *out, Wide a, Wide b) {
  uint64_t carry = 0;
  for (int i = 0; i < LIMBS; ++i) {
    uint64_t v = carry + a.w[i] + b.w[i];
    out->w[i] = (uint32_t)v;
    carry = v >> 32;
  }
  return carry == 0;
}

Wide minus_nat(Wide a, Wide b) {
  uint64_t borrow = 0;
  for (int i = 0; i < LIMBS; ++i) {
    uint64_t sub = borrow + b.w[i];
    borrow = (uint64_t)a.w[i] < sub;
    a.w[i] = (uint32_t)((uint64_t)a.w[i] - sub);
  }
  return borrow ? number(0) : a;
}

int times(Wide *out, Wide a, Wide b) {
  *out = number(0);
  for (int i = 0; i < LIMBS; ++i) {
    uint64_t carry = 0;
    for (int j = 0; j < LIMBS; ++j) {
      uint64_t v = (uint64_t)a.w[i] * b.w[j] + carry;
      if (i+j >= LIMBS) {
        if (v != 0) return 0;
      } else {
        v += out->w[i+j];
        out->w[i+j] = (uint32_t)v;
      }
      carry = v >> 32;
    }
    if (carry != 0) return 0;
  }
  return 1;
}

/* 2^256 has 78 decimal digits. The next remainder is below 10. */
void decimal(Wide n, char out[80]) {
  char rev[80];
  int len = 0;
  do {
    uint64_t rem = 0;
    for (int j = LIMBS-1; j >= 0; --j) {
      uint64_t x = (rem << 32) + n.w[j];
      n.w[j] = (uint32_t)(x / 10);
      rem = x % 10;
    }
    rev[len++] = (char)('0' + rem);
  } while (compare(n, number(0)) > 0);
  for (int j = 0; j < len; ++j) out[j] = rev[len-j-1];
  out[len] = '\0';
}

int word_arg(const char *s, uint64_t *out) {
  uint64_t n = 0;
  if (s == NULL || !*s) return 0;
  for (unsigned i = 0; i <= 20; ++i) {
    if (s[i] == '\0') {
      *out = n;
      return 1;
    }
    if (i == 20 || s[i] < '0' || s[i] > '9') return 0;
    unsigned d = (unsigned)(s[i] - '0');
    if (n > (UINT64_MAX - d) / 10) return 0;
    n = n * 10 + d;
  }
  return 0;
}
