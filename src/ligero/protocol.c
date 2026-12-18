/* VLG1 transcript. All statement inputs are public. The caller passes
   the same program and claim digest used by the S10 execution. */
#include "ligero/internal.h"

static int suite_ok(const Suite *s) {
  return s && s->definition == production_suite.definition &&
         s->trace == production_suite.trace && s->verifier == production_suite.verifier;
}

static void header(unsigned char *b, const Trace *t, const Layout12 *d) {
  memcpy(b,"VLG1",4);
  pack32(b+4,t->n);
  pack32(b+8,t->used);
  pack32(b+12,t->wires);
  pack32(b+16,d->ell);
  pack32(b+20,d->k);
  pack32(b+24,d->columns);
  pack32(b+28,d->queries);
}

static Hash leaf(const Suite *s, unsigned index, const unsigned char *b, unsigned n) {
  Hasher h;
  hash_start(&h,s->trace);
  hash_bytes(&h,"V12L",4);
  hash_word(&h,index);
  hash_field(&h,b,n);
  return hash_end(&h);
}

static Hash join(const Suite *s, unsigned node, Hash left, Hash right) {
  Hasher h;
  hash_start(&h,s->trace);
  hash_bytes(&h,"V12N",4);
  hash_word(&h,node);
  hash_bytes(&h,left.b,32);
  hash_bytes(&h,right.b,32);
  return hash_end(&h);
}

static unsigned column(const Grid12 *grid, unsigned width, unsigned index,
                       unsigned char *b) {
  for (unsigned i = 0; i < width; ++i) pack32(b+4*i,grid->values[i][index]);
  return 4*width;
}

static void commit(const Suite *s, Grid12 *grid, unsigned width) {
  unsigned char b[4*WIDTH12];
  for (unsigned i = 0; i < N12; ++i) {
    unsigned n = column(grid,width,i,b);
    grid->tree[N12+i] = leaf(s,i,b,n);
  }
  for (unsigned i = N12-1; i; --i)
    grid->tree[i] = join(s,i,grid->tree[2*i],grid->tree[2*i+1]);
}

static void reveal(const Grid12 *grid, unsigned width, unsigned index, unsigned char *b) {
  b += column(grid,width,index,b);
  for (unsigned node = N12+index; node > 1; node /= 2) {
    memcpy(b,grid->tree[node^1].b,32);
    b += 32;
  }
}

static int read_fields(const unsigned char *b, unsigned n, F *out) {
  for (unsigned i = 0; i < n; ++i) {
    out[i] = unpack32(b+4*i);
    if (out[i] >= PRIME) return 0;
  }
  return 1;
}

static int authenticate(const Suite *s, unsigned width, unsigned index,
                        const unsigned char *b, const unsigned char *root, F *out) {
  if (!read_fields(b,width,out)) return 0;
  Hash x = leaf(s,index,b,4*width);
  b += 4*width;
  for (unsigned node = N12+index; node > 1; node /= 2) {
    Hash sibling;
    memcpy(sibling.b,b,32);
    b += 32;
    x = (node & 1) ? join(s,node/2,sibling,x) : join(s,node/2,x,sibling);
  }
  return !memcmp(x.b,root,32);
}

typedef struct {
  unsigned alg, counter, next;
  Hash seed, block;
} Draw;

static uint32_t word(Draw *r) {
  if (r->next == 8) {
    Hasher h;
    hash_start(&h,r->alg);
    hash_bytes(&h,"V12R",4);
    hash_bytes(&h,r->seed.b,32);
    hash_word(&h,r->counter++);
    r->block = hash_end(&h);
    r->next = 0;
  }
  return unpack32(r->block.b+4*r->next++);
}

static int draw(Draw *r, F *out) {
  for (unsigned i = 0; i < 32; ++i) {
    uint32_t x = word(r);
    if (x < 2u*PRIME) {
      *out = x % PRIME;
      return 1;
    }
  }
  return 0;
}

static Hash bind_trace(const Trace *t, const Suite *s, Hash claim,
                       const unsigned char *prefix) {
  Hasher h;
  hash_start(&h,s->verifier);
  hash_bytes(&h,"V12T",4);
  hash_word(&h,s->definition);
  hash_word(&h,s->trace);
  hash_word(&h,s->verifier);
  hash_bytes(&h,claim.b,32);
  hash_bytes(&h,prefix,HEAD12);
  for (unsigned i = 0; i < t->n; ++i) {
    for (unsigned j = 0; j < 5; ++j) hash_word(&h,t->row[i].q[j]);
    for (unsigned j = 0; j < 3; ++j) hash_word(&h,t->row[i].wire[j]);
  }
  return hash_end(&h);
}

/* Add one independently weighted difference per later occurrence
   against the first occurrence of its wire. Wire zero includes the
   first constraint and every cell of the padded suffix. */
static int weights(const Trace *t, const Suite *s, Hash seed,
                   Weights12 *w, Hash *bound) {
  unsigned groups = t->n/ELL12;
  Draw r = {0};
  r.alg = s->verifier;
  r.seed = seed;
  r.next = 8;
  for (unsigned i = 0; i < 4*groups; ++i)
    if (!draw(&r,&w->code[i])) return 0;
  for (unsigned i = 0; i < groups; ++i)
    if (!draw(&r,&w->product[i])) return 0;
  F **first = calloc(t->wires,sizeof *first);
  if (!first) return 0;
  int ok = 1;
  w->constant = 0;
  for (unsigned i = 0; ok && i < t->n; ++i) {
    const Row *row = t->row+i;
    unsigned base_row = 4*(i/ELL12), pos = i%ELL12;
    F a;
    if (!draw(&r,&a)) { ok = 0; break; }
    w->constant = fp_add(w->constant,fp_mul(a,row->q[4]));
    w->linear[base_row+3][pos] = fp_mul(a,row->q[0]);
    for (unsigned j = 0; j < 3; ++j) {
      F *at = &w->linear[base_row+j][pos];
      *at = fp_mul(a,row->q[j+1]);
      F **prior = first+row->wire[j];
      if (!*prior) *prior = at;
      else {
        F edge;
        if (!draw(&r,&edge)) { ok = 0; break; }
        *at = fp_add(*at,edge);
        **prior = fp_sub(**prior,edge);
      }
    }
  }
  free(first);
  if (!ok) return 0;
  Hasher h;
  hash_start(&h,s->verifier);
  hash_bytes(&h,"V12W",4);
  hash_bytes(&h,seed.b,32);
  hash_word(&h,w->constant);
  for (unsigned i = 0; i < groups; ++i) hash_word(&h,w->product[i]);
  for (unsigned i = 0; i < 4*groups; ++i) {
    hash_word(&h,w->code[i]);
    if (!transform_base(w->linear[i],ELL12,1)) return 0;
    for (unsigned j = 0; j < ELL12; ++j) hash_word(&h,w->linear[i][j]);
  }
  *bound = hash_end(&h);
  return 1;
}

static int sample_columns(const Suite *s, Hash bound, const unsigned char *b,
                          unsigned *indices) {
  Hasher h;
  hash_start(&h,s->verifier);
  hash_bytes(&h,"V12Q",4);
  hash_bytes(&h,bound.b,32);
  hash_field(&h,b,4*K12);
  hash_field(&h,b+4*K12,4*Q12);
  hash_field(&h,b+4*(K12+Q12),4*P12);
  Draw r = {0};
  r.alg = s->verifier;
  r.seed = hash_end(&h);
  r.next = 8;
  unsigned char seen[N12] = {0};
  unsigned count = 0;
  for (unsigned i = 0; i < 4*T12 && count < T12; ++i) {
    unsigned index = word(&r) & (N12-1);
    if (seen[index]) continue;
    seen[index] = 1;
    indices[count++] = index;
  }
  return count == T12;
}

int ligero_prove(const Trace *t, const Suite *s, Hash claim, Proof *out) {
  Layout12 d;
  if (!t || !out || !suite_ok(s) || !ligero_layout(t->n,&d) ||
      !trace_satisfied(t)) return 0;
  Grid12 *grid = malloc(sizeof *grid);
  Weights12 *w = malloc(sizeof *w);
  unsigned char *b = malloc(d.bytes);
  FILE *rng = fopen("/dev/urandom","rb");
  int ok = grid && w && b && rng && encode12(t,grid,rng);
  if (rng && fclose(rng)) ok = 0;
  unsigned width = 3+4*d.groups, indices[T12];
  F response[RESP12];
  Hash bound;
  if (ok) {
    commit(s,grid,width);
    header(b,t,&d);
    memcpy(b+32,grid->tree[1].b,32);
    ok = weights(t,s,bind_trace(t,s,claim,b),w,&bound) &&
         responses12(&d,grid,w,response) && messages12(w->constant,response);
  }
  if (ok) {
    for (unsigned i = 0; i < RESP12; ++i) pack32(b+HEAD12+4*i,response[i]);
    ok = sample_columns(s,bound,b+HEAD12,indices);
  }
  if (ok) {
    for (unsigned i = 0; i < T12; ++i)
      reveal(grid,width,indices[i],b+FIRST12+i*d.opening);
    out->bytes = b;
    out->n = d.bytes;
  } else free(b);
  free(w);
  free(grid);
  return ok;
}

int ligero_verify(const Trace *t, const Suite *s, Hash claim,
                  const unsigned char *b, size_t size) {
  Layout12 d;
  if (!t || !b || !suite_ok(s) || !ligero_layout(t->n,&d) ||
      size != d.bytes || !trace_shape(t)) return 0;
  unsigned char expected[32];
  header(expected,t,&d);
  F response[RESP12], values[WIDTH12];
  if (memcmp(b,expected,sizeof expected) ||
      !read_fields(b+HEAD12,RESP12,response)) return 0;
  Weights12 *w = malloc(sizeof *w);
  Hash bound;
  unsigned indices[T12], width = 3+4*d.groups;
  int ok = w && weights(t,s,bind_trace(t,s,claim,b),w,&bound) &&
           messages12(w->constant,response) &&
           sample_columns(s,bound,b+HEAD12,indices);
  for (unsigned i = 0; ok && i < T12; ++i) {
    const unsigned char *opening = b+FIRST12+i*d.opening;
    ok = authenticate(s,width,indices[i],opening,b+32,values) &&
         opening12(&d,w,indices[i],values,response);
  }
  free(w);
  return ok;
}
