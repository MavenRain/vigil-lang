#ifndef VIGIL_STARK_PROTOCOL_H
#define VIGIL_STARK_PROTOCOL_H

#include "stark/internal.h"

enum { T_VALUES = 1, T_PRODUCT, T_BOTH, T_FOLD = T_BOTH, ROOTS = MAX_LAYERS+3 };

typedef struct {
  unsigned n, length, rounds, size;
  const Suite *suite;
  unsigned char header[HEADER];
  Hash roots[ROOTS], state;
  Ext beta, gamma, alpha, mix[9], eta[MAX_LAYERS], last;
  unsigned query[QUERIES];
} Protocol;

int initialize(Protocol *p, const Trace *t, const Suite *s, Hash claim);
int challenge(Protocol *p, unsigned tag);
int sample(Protocol *p);
int random_ext(FILE *f, Ext *x);
int random_base(FILE *f, F *x);
void pack_ext(unsigned char *b, Ext x);
int unpack_ext(const unsigned char *b, Ext *x);

typedef struct { unsigned tag, leaves; Hash *node; unsigned char *data; } Tree;
typedef struct {
  unsigned pos, size;
  unsigned char *out;
  const unsigned char *in;
} Cursor;
typedef struct { F abc[2][3]; Ext left[2], right[2]; } PairOpening;
typedef struct { F *v[3]; Ext *z, *q, *r; } Columns;
int put(Cursor *c, const void *data, unsigned size);
const unsigned char *take(Cursor *c, unsigned size);
int commit(Protocol *p, Tree *t, FILE *rng, unsigned tag, const Columns *v,
           const Ext *layer);
void release_tree(Tree *t);
int emit_opening(Cursor *c, const Tree *t, unsigned index);
int authenticate(Cursor *c, const Protocol *p, unsigned tag, unsigned index, PairOpening *o);

typedef struct { F *q[SELECTORS]; } Public;
typedef struct { F *h, *prefix, *weight; } Basis;
int selectors(Public *pub, const Trace *t, unsigned len);
int public_coset(const Protocol *p, Public *pub);
int public_tree(const Protocol *p, const Public *pub, Tree *t);
void release_public(Public *pub);
int basis(Basis *a, unsigned n);
void release_basis(Basis *a);
int evaluate_public(const Public *pub, Basis *a, unsigned n, F x, F out[2][SELECTORS]);

typedef struct { F v[3]; Ext z, next, q, r; } Point;
typedef struct { F vanishing, reciprocal, norm; } Divisor;
int divisor(unsigned n, F x, Divisor *d);
Ext numerator(const Protocol *p, const Point *r, const F *q, F x, F l0);
Ext batch(const Protocol *p, const Point *r, F shift);
Ext fold_pair(Ext plus, Ext minus, F inverse, Ext eta);
int extend(Protocol *p, Columns *v, const Trace *t, FILE *rng);
int product_column(const Protocol *p, Columns *v, const Trace *t,
                   const Public *pub, FILE *rng);
int quotient(const Protocol *p, Columns *v, Public *pub, FILE *rng);
void release_columns(Columns *v);

#endif
