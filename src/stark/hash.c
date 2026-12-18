/* FIPS 202 Keccak-f[1600]. SHA3-256 and Keccak-256 use the same
   136-byte rate with different domain bits. All lanes are little endian. */
#include "stark/internal.h"

/* Fixed after the slot 42 measurements in docs/STARK.md. */
const Suite production_suite = {H_SHA3,H_SHA256,H_KECCAK};

void pack32(unsigned char *p, uint32_t x) {
  for (unsigned i = 0; i < 4; ++i) p[i] = (unsigned char)(x >> (8*i));
}

uint32_t unpack32(const unsigned char *p) {
  uint32_t x = 0;
  for (unsigned i = 0; i < 4; ++i) x |= (uint32_t)p[i] << (8*i);
  return x;
}

static uint64_t rotate(uint64_t x, unsigned d) {
  return d ? (x << d) | (x >> (64-d)) : x;
}

const uint64_t *keccak_rounds(void) {
  static const uint64_t rc[24] = {
    UINT64_C(0x0000000000000001), UINT64_C(0x0000000000008082),
    UINT64_C(0x800000000000808a), UINT64_C(0x8000000080008000),
    UINT64_C(0x000000000000808b), UINT64_C(0x0000000080000001),
    UINT64_C(0x8000000080008081), UINT64_C(0x8000000000008009),
    UINT64_C(0x000000000000008a), UINT64_C(0x0000000000000088),
    UINT64_C(0x0000000080008009), UINT64_C(0x000000008000000a),
    UINT64_C(0x000000008000808b), UINT64_C(0x800000000000008b),
    UINT64_C(0x8000000000008089), UINT64_C(0x8000000000008003),
    UINT64_C(0x8000000000008002), UINT64_C(0x8000000000000080),
    UINT64_C(0x000000000000800a), UINT64_C(0x800000008000000a),
    UINT64_C(0x8000000080008081), UINT64_C(0x8000000000008080),
    UINT64_C(0x0000000080000001), UINT64_C(0x8000000080008008)
  };
  return rc;
}

const unsigned *keccak_rotations(void) {
  static const unsigned rho[25] = {
    0,1,62,28,27,36,44,6,55,20,3,10,43,25,39,41,45,15,21,8,18,2,61,56,14
  };
  return rho;
}

static void permute(uint64_t *a) {
  const uint64_t *rc = keccak_rounds();
  const unsigned *rho = keccak_rotations();
  uint64_t col[5], b[25];
  for (unsigned r = 0; r < 24; ++r) {
    for (unsigned i = 0; i < 5; ++i)
      col[i] = a[i]^a[i+5]^a[i+10]^a[i+15]^a[i+20];
    for (unsigned i = 0; i < 5; ++i) {
      uint64_t d = col[(i+4)%5]^rotate(col[(i+1)%5],1);
      for (unsigned j = 0; j < 5; ++j) {
        unsigned k = i+5*j;
        b[j+5*((2*i+3*j)%5)] = rotate(a[k]^d,rho[k]);
      }
    }
    for (unsigned j = 0; j < 25; j += 5) {
      for (unsigned i = 0; i < 5; ++i)
        a[j+i] = b[j+i]^((~b[j+(i+1)%5]) & b[j+(i+2)%5]);
    }
    a[0] ^= rc[r];
  }
}

const char *hash_name(unsigned alg) {
  switch (alg) {
    case H_SHA256: return "sha256";
    case H_SHA3: return "sha3-256";
    case H_KECCAK: return "keccak256";
    default: return "invalid";
  }
}

void hash_start(Hasher *h, unsigned alg) {
  memset(h,0,sizeof *h);
  h->alg = alg;
  if (alg == H_SHA256) sha256_start(&h->u.sha);
}

void hash_bytes(Hasher *h, const void *data, size_t n) {
  if (h->alg == H_SHA256) {
    if (n) sha256_write(&h->u.sha,data,n);
    return;
  }
  const unsigned char *p = data;
  for (size_t i = 0; i < n; ++i) {
    h->u.state[h->fill/8] ^= (uint64_t)p[i] << (8*(h->fill%8));
    if (++h->fill == 136) {
      permute(h->u.state);
      h->fill = 0;
    }
  }
}

void hash_word(Hasher *h, uint32_t x) {
  unsigned char p[4];
  pack32(p,x);
  hash_bytes(h,p,4);
}

void hash_field(Hasher *h, const void *data, size_t n) {
  hash_word(h,(uint32_t)n);
  hash_word(h,(uint32_t)((uint64_t)n >> 32));
  hash_bytes(h,data,n);
}

Hash hash_end(Hasher *h) {
  Hash d;
  if (h->alg == H_SHA256) sha256_end(&h->u.sha,d.b);
  else {
    uint64_t suffix = h->alg == H_SHA3 ? 6u : 1u;
    h->u.state[h->fill/8] ^= suffix << (8*(h->fill%8));
    h->u.state[16] ^= UINT64_C(0x8000000000000000);
    permute(h->u.state);
    for (unsigned i = 0; i < 32; ++i)
      d.b[i] = (unsigned char)(h->u.state[i/8] >> (8*(i%8)));
  }
  return d;
}
