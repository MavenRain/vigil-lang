/* Commit two evaluations at x and -x in each salted leaf. The
   transcript fixes the tree, level, address and expected encoding. */
#include "stark/protocol.h"

int put(Cursor *c, const void *data, unsigned size) {
  if (!c->out || c->pos > c->size || size > c->size-c->pos) return 0;
  memcpy(c->out+c->pos,data,size);
  c->pos += size;
  return 1;
}

const unsigned char *take(Cursor *c, unsigned size) {
  if (!c->in || c->pos > c->size || size > c->size-c->pos) return NULL;
  const unsigned char *p = c->in+c->pos;
  c->pos += size;
  return p;
}

static unsigned width_of(unsigned tag) {
  if (tag == T_VALUES) return 56;
  return tag == T_BOTH ? 96 : 64;
}

static unsigned leaves(const Protocol *p, unsigned tag) {
  return (p->length/2) >> (tag <= T_BOTH ? 0 : tag-T_BOTH);
}

static Hash digest(const Protocol *p, unsigned tag, unsigned index,
                   const unsigned char *a, const unsigned char *b) {
  Hasher h;
  hash_start(&h,tag && tag <= T_BOTH ? p->suite->trace : p->suite->verifier);
  hash_bytes(&h,b ? "V10N" : "V10L",4);
  hash_word(&h,tag);
  hash_word(&h,leaves(p,tag));
  hash_word(&h,index);
  hash_bytes(&h,a,b ? 32 : width_of(tag));
  if (b) hash_bytes(&h,b,32);
  return hash_end(&h);
}

/* Tag zero is outside VST1. This auxiliary tree has no salt and
   commits only to the eight public polynomials on the two sides.
   Its root is a program constant. It never advances the transcript. */
int public_tree(const Protocol *p, const Public *pub, Tree *t) {
  unsigned n = p->length/2;
  if (!n || n > RATE*MAX_ROWS/2 || (n & (n-1))) return 0;
  t->tag = 0;
  t->leaves = n;
  t->node = malloc(2*n*sizeof *t->node);
  t->data = malloc((size_t)n*64);
  if (!t->node || !t->data) return 0;
  for (unsigned i = 0; i < n; ++i) {
    unsigned char *dst = t->data+64*i;
    for (unsigned j = 0; j < SELECTORS; ++j) {
      pack32(dst+4*j,pub->q[j][i]);
      pack32(dst+32+4*j,pub->q[j][i+n]);
    }
    t->node[n+i] = digest(p,0,n+i,dst,NULL);
  }
  for (unsigned j = n-1; j; --j)
    t->node[j] = digest(p,0,j,t->node[2*j].b,t->node[2*j+1].b);
  return 1;
}

static void encode_value(unsigned char *dst, unsigned tag, unsigned i,
                         const Columns *v, const Ext *layer) {
  if (tag == T_VALUES) {
    for (unsigned j = 0; j < 3; ++j) pack32(dst+4*j,v->v[j][i]);
  } else if (tag == T_PRODUCT) pack_ext(dst,v->z[i]);
  else if (tag == T_BOTH) {
    pack_ext(dst,v->q[i]);
    pack_ext(dst+16,v->r[i]);
  } else pack_ext(dst,layer[i]);
}

int commit(Protocol *p, Tree *t, FILE *rng, unsigned tag, const Columns *v,
           const Ext *layer) {
  if (!tag || tag > p->rounds+2 || (tag <= T_BOTH ? !v : !layer)) return 0;
  unsigned n = leaves(p,tag), size = width_of(tag);
  t->tag = tag;
  t->leaves = n;
  t->node = malloc(2*n*sizeof *t->node);
  t->data = malloc((size_t)n*size);
  if (!t->node || !t->data) return 0;
  for (unsigned i = 0; i < n; ++i) {
    unsigned char *dst = t->data+i*size;
    if (fread(dst,1,32,rng) != 32) return 0;
    encode_value(dst+32,tag,i,v,layer);
    encode_value(dst+32+(size-32)/2,tag,i+n,v,layer);
    t->node[n+i] = digest(p,tag,n+i,dst,NULL);
  }
  for (unsigned j = n-1; j; --j)
    t->node[j] = digest(p,tag,j,t->node[2*j].b,t->node[2*j+1].b);
  p->roots[tag] = t->node[1];
  return challenge(p,tag);
}

void release_tree(Tree *t) {
  free(t->data);
  free(t->node);
}

int emit_opening(Cursor *c, const Tree *t, unsigned index) {
  unsigned size = width_of(t->tag);
  if (index >= t->leaves || !put(c,t->data+index*size,size)) return 0;
  for (unsigned i = t->leaves+index; i > 1; i /= 2)
    if (!put(c,t->node[i^1].b,32)) return 0;
  return 1;
}

int authenticate(Cursor *c, const Protocol *p, unsigned tag, unsigned index,
                 PairOpening *o) {
  if (!tag || tag > p->rounds+2) return 0;
  unsigned size = width_of(tag), n = leaves(p,tag);
  const unsigned char *data = take(c,size);
  if (!data || index >= n) return 0;
  unsigned i = n+index;
  Hash h = digest(p,tag,i,data,NULL);
  while (i > 1) {
    const unsigned char *sibling = take(c,32);
    if (!sibling) return 0;
    h = (i & 1) ? digest(p,tag,i/2,sibling,h.b) : digest(p,tag,i/2,h.b,sibling);
    i /= 2;
  }
  if (memcmp(h.b,p->roots[tag].b,32)) return 0;
  for (unsigned j = 0; j < 2; ++j) {
    const unsigned char *src = data+32+j*((size-32)/2);
    if (tag == T_VALUES) {
      for (unsigned k = 0; k < 3; ++k) {
        o->abc[j][k] = unpack32(src+4*k);
        if (o->abc[j][k] >= PRIME) return 0;
      }
    } else {
      if (!unpack_ext(src,&o->left[j])) return 0;
      if (tag == T_BOTH && !unpack_ext(src+16,&o->right[j])) return 0;
    }
  }
  return 1;
}
