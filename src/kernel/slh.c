/* FIPS 205, pure SLH-DSA-SHA2-128s with empty context. Verification only.
   All coordinates and loop bounds below are for this parameter set. */
#include <string.h>
#include "kernel/sha256.h"
#include "kernel/slh.h"

typedef unsigned char Byte;
enum {
  N = 16, CHAINS = 35, LAYERS = 7, XMSS = 9, FORS = 14, HEIGHT = 12,
  WOTS_HASH = 0, WOTS_PK = 1, TREE = 2, FORS_TREE = 3, FORS_ROOTS = 4
};
typedef struct {
  Sha256 seeded;
  unsigned layer;
  uint64_t tree;
} Tree;

static void put_word(Byte out[4], uint32_t x) {
  for (unsigned i=0;i<4;i++) out[i] = (Byte)(x >> (24-8*i));
}

/* Section 11.2.1. Construct a fresh compressed address for every hash.
   The first block of PK.seed and zero padding was already compressed. */
static void tweak(const Tree *t, unsigned kind, unsigned key, unsigned a,
                  unsigned b, const Byte *data, size_t len, Byte out[N]) {
  Byte addr[22], digest[32];
  addr[0] = (Byte)t->layer;
  for (unsigned i=0;i<8;i++) addr[1+i] = (Byte)(t->tree >> (56-8*i));
  addr[9] = (Byte)kind;
  put_word(addr+10,key);
  put_word(addr+14,a);
  put_word(addr+18,b);
  Sha256 hash = t->seeded;
  sha256_write(&hash,addr,sizeof addr);
  sha256_write(&hash,data,len);
  sha256_end(&hash,digest);
  memcpy(out,digest,N);
}

static void ascend(const Tree *t, unsigned kind, unsigned key, unsigned pos,
                   const Byte *path, unsigned height, Byte node[N]) {
  for (unsigned h=1;h<=height;h++) {
    Byte children[2*N];
    unsigned side = pos & 1u;
    memcpy(children+side*N,node,N);
    memcpy(children+(1-side)*N,path+(h-1)*N,N);
    pos >>= 1;
    tweak(t,kind,key,h,pos,children,sizeof children,node);
  }
}

/* Algorithm 17. Each three digest bytes select two 12-bit leaves.
   Index nodes across the whole forest, including the tree offset. */
static void fors_root(const Tree *t, unsigned leaf, const Byte *sig,
                      const Byte md[21], Byte root[N]) {
  Byte roots[FORS*N];
  for (unsigned i=0;i<FORS;i++) {
    const Byte *bits = md+3*(i/2);
    unsigned local = i%2 ? ((bits[1]&15u)<<8) | bits[2]
                         : ((unsigned)bits[0]<<4) | (bits[1]>>4);
    unsigned index = (i<<HEIGHT) | local;
    Byte *node = roots+i*N;
    const Byte *part = sig+i*(HEIGHT+1)*N;
    tweak(t,FORS_TREE,leaf,0,index,part,N,node);
    ascend(t,FORS_TREE,leaf,index,part+N,HEIGHT,node);
  }
  tweak(t,FORS_ROOTS,leaf,0,0,roots,sizeof roots,root);
}

/* Algorithms 8 and 11. The 12-bit checksum is read high digit first. */
static void xmss_root(const Tree *t, unsigned leaf, const Byte *sig, Byte root[N]) {
  Byte ends[CHAINS*N];
  unsigned digits[CHAINS], check = 0;
  for (unsigned i=0;i<2*N;i++) {
    digits[i] = (root[i/2] >> (i%2 ? 0 : 4)) & 15u;
    check += 15-digits[i];
  }
  for (unsigned i=0;i<3;i++) digits[2*N+i] = (check >> (8-4*i)) & 15u;
  for (unsigned i=0;i<CHAINS;i++) {
    Byte *end = ends+i*N;
    memcpy(end,sig+i*N,N);
    for (unsigned j=digits[i];j<15;j++) tweak(t,WOTS_HASH,leaf,i,j,end,N,end);
  }
  tweak(t,WOTS_PK,leaf,0,0,ends,sizeof ends,root);
  ascend(t,TREE,0,leaf,sig+CHAINS*N,XMSS,root);
}

/* A 30-byte output needs only counter zero of MGF1-SHA-256. */
static void message_digest(const Byte *pk, const Byte *r, const Byte *msg,
                           size_t size, Byte out[32]) {
  const Byte zero[4] = {0};
  Sha256 h;
  Byte inner[32];
  sha256_start(&h);
  sha256_write(&h,r,N);
  sha256_write(&h,pk,SLH_KEY);
  sha256_write(&h,zero,2);
  sha256_write(&h,msg,size);
  sha256_end(&h,inner);
  sha256_start(&h);
  sha256_write(&h,r,N);
  sha256_write(&h,pk,N);
  sha256_write(&h,inner,sizeof inner);
  sha256_write(&h,zero,sizeof zero);
  sha256_end(&h,out);
}

int slh_verify(const SlhEvidence *e, size_t size, size_t key_offset) {
  if (!e || size > SLH_MESSAGE || size < SLH_HEADER+SLH_KEY+1+8 ||
      key_offset < SLH_HEADER || key_offset > size-SLH_KEY-1-8 ||
      (key_offset-SLH_HEADER)%(SLH_KEY+1)) return 0;
  if (SLH_SIG != N*(1+FORS*(1+HEIGHT)+LAYERS*(CHAINS+XMSS))) return 0;
  const Byte *msg = e->message, *sig = e->signature, *pk = msg+key_offset;
  Byte md[32], root[N], padded[64] = {0};
  message_digest(pk,sig,msg,size,md);
  Tree t;
  memcpy(padded,pk,N);
  sha256_start(&t.seeded);
  sha256_write(&t.seeded,padded,sizeof padded);
  t.layer = 0;
  t.tree = md[21] & 63u;
  for (unsigned i=22;i<28;i++) t.tree = (t.tree<<8) | md[i];
  unsigned leaf = ((md[28]&1u)<<8) | md[29];
  fors_root(&t,leaf,sig+N,md,root);
  const Byte *layers = sig+(1+FORS*(1+HEIGHT))*N;
  for (unsigned i=0;i<LAYERS;i++) {
    t.layer = i;
    xmss_root(&t,leaf,layers+i*(CHAINS+XMSS)*N,root);
    leaf = (unsigned)(t.tree & 511u);
    t.tree >>= XMSS;
  }
  return !memcmp(root,pk+N,N);
}
