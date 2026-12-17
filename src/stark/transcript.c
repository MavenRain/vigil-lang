/* One unambiguous order for roots, challenges, the last constant
   and the query set. No parameters are parsed from a proof. */
#include "stark/protocol.h"

void pack_ext(unsigned char *b, Ext x) {
  pack32(b,x.a);
  pack32(b+4,x.b);
  pack32(b+8,x.c);
  pack32(b+12,x.d);
}

int unpack_ext(const unsigned char *b, Ext *x) {
  x->a = unpack32(b);
  x->b = unpack32(b+4);
  x->c = unpack32(b+8);
  x->d = unpack32(b+12);
  return x->a < PRIME && x->b < PRIME && x->c < PRIME && x->d < PRIME;
}

int random_base(FILE *f, F *x) {
  unsigned char b[4];
  for (unsigned i = 0; i < 32; ++i) {
    if (fread(b,1,4,f) != 4) return 0;
    *x = unpack32(b) & UINT32_C(0x7fffffff);
    if (*x < PRIME) return 1;
  }
  return 0;
}

int random_ext(FILE *f, Ext *x) {
  return random_base(f,&x->a) && random_base(f,&x->b) &&
         random_base(f,&x->c) && random_base(f,&x->d);
}

/* Each draw advances the state. Retain the first four reduced
   coordinates from consecutive blocks. Reject exhausted draws. */
static void absorb(Protocol *p, unsigned tag, const void *data, unsigned len) {
  Hasher h;
  hash_start(&h,p->suite->verifier);
  hash_bytes(&h,"V10F",4);
  hash_word(&h,tag);
  hash_bytes(&h,p->state.b,32);
  hash_field(&h,data,len);
  p->state = hash_end(&h);
}

static int draw(Protocol *p, Ext *x) {
  F a[4];
  unsigned used = 0;
  for (unsigned r = 0; r < 16 && used < 4; ++r) {
    absorb(p,100,NULL,0);
    for (unsigned i = 0; i < 32 && used < 4; i += 4) {
      F w = unpack32(p->state.b+i) & UINT32_C(0x7fffffff);
      if (w < PRIME) a[used++] = w;
    }
  }
  if (used != 4) return 0;
  Ext e = {a[0],a[1],a[2],a[3]};
  *x = e;
  return !xeq(e,base(0));
}

static int valid_hash(unsigned alg) { return alg >= H_SHA256 && alg <= H_KECCAK; }

int initialize(Protocol *p, const Trace *t, const Suite *s, Hash claim) {
  if (!trace_shape(t) || !valid_hash(s->definition) || !valid_hash(s->trace) ||
      !valid_hash(s->verifier) || s->definition == s->trace ||
      s->definition == s->verifier || s->trace == s->verifier) return 0;
  memset(p,0,sizeof *p);
  p->n = t->n;
  p->length = t->n*RATE;
  p->suite = s;
  for (unsigned k = DEGREE*t->n; k > 1; k /= 2) p->rounds++;
  if (p->rounds > MAX_LAYERS || MASK*4 > t->n || p->rounds < 2) return 0;
  unsigned depth = p->rounds+1;
  unsigned each = 56+64+64+96+4*depth*32;
  for (unsigned j = 1; j < p->rounds; ++j) each += 64+(depth-j)*32;
  p->size = HEADER+32*(p->rounds+2)+16+QUERIES*each;
  if (p->size > MAX_PROOF) return 0;
  memcpy(p->header,"VST1",4);
  p->header[4] = (unsigned char)s->definition;
  p->header[5] = (unsigned char)s->trace;
  p->header[6] = (unsigned char)s->verifier;
  pack32(p->header+8,t->used);
  pack32(p->header+12,t->n);
  memcpy(p->header+16,claim.b,32);
  absorb(p,0,p->header,HEADER);
  return 1;
}

int challenge(Protocol *p, unsigned tag) {
  if (!tag || tag > p->rounds+2) return 0;
  absorb(p,tag,p->roots[tag].b,32);
  if (tag == T_VALUES) return draw(p,&p->beta) && draw(p,&p->gamma);
  if (tag == T_PRODUCT) return draw(p,&p->alpha);
  if (tag == T_BOTH) {
    for (unsigned i = 0; i < 9; ++i)
      if (!draw(p,&p->mix[i])) return 0;
  }
  return draw(p,&p->eta[tag-T_BOTH]);
}

int sample(Protocol *p) {
  unsigned char data[16];
  pack_ext(data,p->last);
  absorb(p,101,data,16);
  unsigned count = 0;
  for (unsigned round = 0; count < QUERIES && round < 128; ++round) {
    absorb(p,102,NULL,0);
    for (unsigned k = 0; k < 32 && count < QUERIES; k += 4) {
      unsigned j = unpack32(p->state.b+k) & (p->length/2-1);
      unsigned i = 0;
      while (i < count && p->query[i] != j) ++i;
      if (i == count) p->query[count++] = j;
    }
  }
  return count == QUERIES;
}
