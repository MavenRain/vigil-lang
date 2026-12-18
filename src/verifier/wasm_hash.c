/* Hash inputs are fixed frames of 48 to 112 bytes. Keccak uses one
   rate block. The SHA-256 frames always require two 64-byte blocks.
   Both functions are private and only called with checked lengths. */
#include "verifier/wasm.h"

static void pad(Wasm11 *m, unsigned width, unsigned bit) {
  w_i32(m,VP_BUFFER); wget11(m,0); w_byte(m,0x6a);
  w_i32(m,0);
  w_i32(m,width); wget11(m,0); w_byte(m,0x6b);
  w_fill(m);
  wget11(m,0); w_i32(m,bit); w_memory(m,0x3a,VP_BUFFER);
}

static void fixed_byte(Wasm11 *m, unsigned address, unsigned local, unsigned shift) {
  w_i32(m,address); wget11(m,local);
  if (shift) { w_i32(m,shift); w_byte(m,0x76); }
  w_memory(m,0x3a,0);
}

static void rotate64(Wasm11 *m, unsigned n) {
  if (n) { w_i64(m,n); w_byte(m,0x89); }
}

void w_keccak(Wasm11 *m) {
  enum { OFFSET = 1, A0 = 2, COL = A0+25, TMP = COL+5, B0 = TMP+1 };
  const unsigned *rho = keccak_rotations();
  w_byte(m,2);
  w_byte(m,1); w_byte(m,W_I32);
  w_byte(m,56); w_byte(m,W_I64);
  pad(m,136,1);
  w_i32(m,VP_BUFFER+135); w_i32(m,128); w_memory(m,0x3a,0);
  for (unsigned i = 0; i < 17; ++i) {
    w_i32(m,VP_BUFFER+i*8); w_memory(m,0x29,0); wset11(m,A0+i);
  }
  w_byte(m,0x03); w_byte(m,0x40);
  for (unsigned i = 0; i < 5; ++i) {
    wget11(m,A0+i);
    for (unsigned j = 1; j < 5; ++j) { wget11(m,A0+i+5*j); w_byte(m,0x85); }
    wset11(m,COL+i);
  }
  for (unsigned i = 0; i < 5; ++i) {
    wget11(m,COL+(i+4)%5); wget11(m,COL+(i+1)%5); rotate64(m,1);
    w_byte(m,0x85); wset11(m,TMP);
    for (unsigned j = 0; j < 5; ++j) {
      unsigned k = i+5*j;
      wget11(m,A0+k); wget11(m,TMP); w_byte(m,0x85);
      rotate64(m,rho[k]); wset11(m,B0+j+5*((2*i+3*j)%5));
    }
  }
  for (unsigned j = 0; j < 25; j += 5) {
    for (unsigned i = 0; i < 5; ++i) {
      wget11(m,B0+j+i); wget11(m,B0+j+(i+1)%5); w_i64(m,UINT64_MAX); w_byte(m,0x85);
      wget11(m,B0+j+(i+2)%5); w_byte(m,0x83); w_byte(m,0x85);
      wset11(m,A0+j+i);
    }
  }
  wget11(m,A0); wget11(m,OFFSET); w_memory(m,0x29,W_TABLE); w_byte(m,0x85); wset11(m,A0);
  wget11(m,OFFSET); w_i32(m,8); w_byte(m,0x6a); w_imm(m,0x22,OFFSET);
  w_i32(m,24*8); w_byte(m,0x49); w_imm(m,0x0d,0); w_byte(m,0x0b);
  for (unsigned i = 0; i < 4; ++i) {
    w_i32(m,VP_HASH+i*8); wget11(m,A0+i); w_memory(m,0x37,0);
  }
}

static void rotate32(Wasm11 *m, unsigned local, unsigned n) {
  wget11(m,local); w_i32(m,n); w_byte(m,0x78);
}

static void sigma(Wasm11 *m, unsigned local, unsigned a, unsigned b, unsigned c, int small) {
  rotate32(m,local,a); rotate32(m,local,b); w_byte(m,0x73);
  if (small) { wget11(m,local); w_i32(m,c); w_byte(m,0x76); }
  else rotate32(m,local,c);
  w_byte(m,0x73);
}

enum { BLOCK = 1, INITIAL = 2, WORK = INITIAL+8, SUM = WORK+8, W0 = SUM+1 };

static void schedule(Wasm11 *m) {
  for (unsigned i = 0; i < 16; ++i) {
    for (unsigned j = 0; j < 4; ++j) {
      if (j) { w_i32(m,8); w_byte(m,0x74); }
      wget11(m,BLOCK); w_memory(m,0x2d,4*i+j);
      if (j) w_byte(m,0x72);
    }
    wset11(m,W0+i);
  }
  for (unsigned i = W0+16; i < W0+64; ++i) {
    wget11(m,i-16); sigma(m,i-15,7,18,3,1); w_byte(m,0x6a);
    wget11(m,i-7); w_byte(m,0x6a);
    sigma(m,i-2,17,19,10,1); w_byte(m,0x6a);
    wset11(m,i);
  }
}

static unsigned lane(unsigned round, unsigned i) {
  return WORK+(64-round+i)%8;
}

static void compress(Wasm11 *m) {
  const uint32_t *k = sha256_rounds();
  for (unsigned i = 0; i < 8; ++i) { wget11(m,INITIAL+i); wset11(m,WORK+i); }
  for (unsigned i = 0; i < 64; ++i) {
    unsigned a = lane(i,0), b = lane(i,1), c = lane(i,2), d = lane(i,3);
    unsigned e = lane(i,4), f = lane(i,5), g = lane(i,6), h = lane(i,7);
    wget11(m,h); sigma(m,e,6,11,25,0); w_byte(m,0x6a);
    wget11(m,e); wget11(m,f); wget11(m,g); w_byte(m,0x73);
    w_byte(m,0x71); wget11(m,g); w_byte(m,0x73); w_byte(m,0x6a);
    w_i32(m,k[i]); w_byte(m,0x6a); wget11(m,W0+i); w_byte(m,0x6a); wset11(m,SUM);
    wget11(m,d); wget11(m,SUM); w_byte(m,0x6a); wset11(m,d);
    sigma(m,a,2,13,22,0);
    wget11(m,a); wget11(m,b); w_byte(m,0x71);
    wget11(m,a); wget11(m,b); w_byte(m,0x73); wget11(m,c); w_byte(m,0x71);
    w_byte(m,0x73); w_byte(m,0x6a); wget11(m,SUM); w_byte(m,0x6a); wset11(m,h);
  }
  for (unsigned i = 0; i < 8; ++i) {
    wget11(m,INITIAL+i); wget11(m,WORK+i); w_byte(m,0x6a); wset11(m,INITIAL+i);
  }
}

void w_sha(Wasm11 *m) {
  Sha256 iv;
  sha256_start(&iv);
  w_byte(m,1); w_unsigned(m,W0+63); w_byte(m,W_I32);
  pad(m,128,128);
  fixed_byte(m,VP_BUFFER+126,0,5);
  w_i32(m,VP_BUFFER+127); wget11(m,0); w_i32(m,3); w_byte(m,0x74); w_memory(m,0x3a,0);
  for (unsigned i = 0; i < 8; ++i) { w_i32(m,iv.h[i]); wset11(m,INITIAL+i); }
  w_i32(m,VP_BUFFER); wset11(m,BLOCK);
  w_byte(m,0x03); w_byte(m,0x40);
  schedule(m);
  compress(m);
  wget11(m,BLOCK); w_i32(m,64); w_byte(m,0x6a); w_imm(m,0x22,BLOCK);
  w_i32(m,VP_BUFFER+128); w_byte(m,0x49); w_imm(m,0x0d,0); w_byte(m,0x0b);
  for (unsigned i = 0; i < 8; ++i)
    for (unsigned j = 0; j < 4; ++j)
      fixed_byte(m,VP_HASH+4*i+j,INITIAL+i,24-8*j);
}
