/* SHA-256 for S3 fixtures. Each field has an unsigned big-endian byte
   length. A different domain starts the three kinds of local test key. */
#include "store/internal.h"

static uint32_t rotr(uint32_t x, unsigned n) {
  return (x >> n) | (x << (32-n));
}

static void compress(Digest *d) {
  static const uint32_t round[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
  };
  uint32_t w[64];
  for (int i=0;i<16;i++) {
    const unsigned char *p = d->block+4*i;
    w[i] = (uint32_t)p[0]<<24 | (uint32_t)p[1]<<16 | (uint32_t)p[2]<<8 | p[3];
  }
  for (int i=16;i<64;i++) {
    uint32_t x = w[i-15], y = w[i-2];
    w[i] = w[i-16] + (rotr(x,7)^rotr(x,18)^(x>>3)) + w[i-7] +
           (rotr(y,17)^rotr(y,19)^(y>>10));
  }
  uint32_t a=d->h[0], b=d->h[1], c=d->h[2], e=d->h[4];
  uint32_t f=d->h[5], g=d->h[6], h=d->h[7], j=d->h[3];
  for (int i=0;i<64;i++) {
    uint32_t t = h + (rotr(e,6)^rotr(e,11)^rotr(e,25)) + ((e&f)^(~e&g)) + round[i] + w[i];
    uint32_t u = (rotr(a,2)^rotr(a,13)^rotr(a,22)) + ((a&b)^(b&c)^(c&a));
    h=g; g=f; f=e; e=j+t; j=c; c=b; b=a; a=t+u;
  }
  d->h[0]+=a; d->h[1]+=b; d->h[2]+=c; d->h[3]+=j;
  d->h[4]+=e; d->h[5]+=f; d->h[6]+=g; d->h[7]+=h;
}

static void push_byte(Digest *d, unsigned char x) {
  d->block[d->bytes % 64] = x;
  d->bytes++;
  if (d->bytes % 64 == 0) compress(d);
}

static void push_length(Digest *d, uint64_t n) {
  for (int i=7;i>=0;i--) push_byte(d,(unsigned char)(n>>(8*i)));
}

void digest_field(Digest *d, const void *data, size_t n) {
  const unsigned char *p = data;
  push_length(d,n);
  for (size_t i=0;i<n;i++) push_byte(d,p[i]);
}

void digest_text(Digest *d, const char *s) {
  digest_field(d,s,strlen(s));
}

void digest_init(Digest *d, const char *domain) {
  static const uint32_t iv[8] = {
    0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
    0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19
  };
  memcpy(d->h,iv,sizeof iv);
  d->bytes = 0;
  digest_text(d,domain);
}

void digest_finish(Digest *d, char out[KEY_SIZE]) {
  static const char hex[] = "0123456789abcdef";
  uint64_t bits = d->bytes * 8;
  push_byte(d,128);
  while (d->bytes % 64 != 56) push_byte(d,0);
  push_length(d,bits);
  memcpy(out,"t3-",3);
  for (int i=0;i<64;i++) out[3+i] = hex[(d->h[i/8] >> (28-4*(i%8))) & 15];
  out[67] = 0;
}
