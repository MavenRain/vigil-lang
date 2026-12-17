/* Lower only the certified topological graph. The witness supplies
   values. Widths, selectors, step count and wire numbers depend only
   on public data. The verifier can fill hidden inputs with zero. */
#include "stark/internal.h"

enum { RADIX = 4096, BITS = 12, DIGITS = (32*LIMBS+BITS-1)/BITS };
typedef struct { unsigned id; F value; } Cell;
typedef struct { Cell d[DIGITS]; unsigned len; } Value;
typedef struct { Trace *t; int ok; } Builder;
static const Cell zero = {0,0};

int trace_begin(Trace *t) {
  memset(t,0,sizeof *t);
  t->row = calloc(MAX_ROWS,sizeof *t->row);
  if (!t->row) return 0;
  t->row[0].q[1] = 1;
  t->used = t->wires = 1;
  return 1;
}

static Cell fresh_cell(Builder *b, F x) {
  if (!b->ok || b->t->wires >= 3*MAX_ROWS || x >= PRIME) {
    b->ok = 0;
    return zero;
  }
  Cell c = {b->t->wires++,x};
  return c;
}

static void gate(Builder *b, Cell a, Cell d, Cell c, F m, F l, F r, F o, F k) {
  if (!b->ok || b->t->used >= MAX_ROWS) { b->ok = 0; return; }
  Row row = {{m,l,r,o,k},{a.id,d.id,c.id},{a.value,d.value,c.value}};
  b->t->row[b->t->used++] = row;
}

static void require(Builder *b, Cell x, F v) {
  gate(b,x,zero,zero,0,1,0,0,fp_sub(0,v));
}

static Cell known(Builder *b, F v) {
  Cell x = fresh_cell(b,v);
  require(b,x,v);
  return x;
}

static Cell bit(Builder *b, F v) {
  Cell x = fresh_cell(b,v);
  gate(b,x,x,zero,1,PRIME-1,0,0,0);
  return x;
}

static Cell linear(Builder *b, Cell x, F l, Cell y, F r, F k) {
  Cell z = fresh_cell(b,fp_add(fp_add(fp_mul(l,x.value),fp_mul(r,y.value)),k));
  gate(b,x,y,z,0,l,r,PRIME-1,k);
  return z;
}

static Cell sum(Builder *b, Cell x, Cell y) { return linear(b,x,1,y,1,0); }
static Cell diff(Builder *b, Cell x, Cell y) { return linear(b,x,1,y,PRIME-1,0); }
static Cell invert_bit(Builder *b, Cell x) { return linear(b,x,PRIME-1,zero,0,1); }

static Cell mul_cell(Builder *b, Cell x, Cell y) {
  Cell z = fresh_cell(b,fp_mul(x.value,y.value));
  gate(b,x,y,z,1,0,0,PRIME-1,0);
  return z;
}

/* At most 17 bits. Each prefix is below p. */
static Cell bounded(Builder *b, unsigned x, unsigned bits) {
  Cell z = zero;
  for (unsigned i = bits; i; --i) {
    Cell next = bit(b,(x >> (i-1)) & 1u);
    z = i == bits ? next : linear(b,z,2,next,1,0);
  }
  return z;
}

static Cell is_zero(Builder *b, Cell x) {
  Cell z = fresh_cell(b,x.value == 0);
  Cell y = fresh_cell(b,fp_pow(x.value,PRIME-2));
  gate(b,x,y,z,1,0,0,1,PRIME-1);
  gate(b,x,z,zero,1,0,0,0,0);
  return z;
}

static unsigned digits(Wide w) {
  for (unsigned i = LIMBS*32; i; --i)
    if ((w.w[(i-1)/32] >> ((i-1)%32)) & 1u) return (i+BITS-1)/BITS;
  return 1;
}

static unsigned digit(Wide w, unsigned i) {
  unsigned k = i*BITS/32, shift = i*BITS%32;
  uint64_t pair = w.w[k];
  if (k+1 < LIMBS) pair |= (uint64_t)w.w[k+1] << 32;
  return (unsigned)(pair >> shift) & (RADIX-1);
}

static Cell at_digit(const Value *x, unsigned i) {
  return i < x->len ? x->d[i] : zero;
}

static void literal(Builder *b, Value *v, Wide w, Wide high, int hidden) {
  v->len = digits(high);
  for (unsigned j = 0; j < v->len; ++j) {
    unsigned d = digit(w,j);
    v->d[j] = hidden ? bounded(b,d,j==5 ? 4 : BITS) : known(b,d);
  }
}

/* Compute a-b over a shared number of digits. The final borrow is
   exactly a<b. A saturating subtraction clears the digits on borrow. */
static void subtract(Builder *b, Value *z, const Value *x, const Value *y, int op) {
  unsigned n = x->len > y->len ? x->len : y->len;
  Cell borrow = zero, out[DIGITS];
  for (unsigned i = 0; i < n; ++i) {
    Cell a = at_digit(x,i), d = at_digit(y,i);
    Cell partial = diff(b,diff(b,a,d),borrow);
    unsigned r = RADIX+a.value-d.value-borrow.value;
    borrow = bit(b,r < RADIX);
    out[i] = bounded(b,r % RADIX,BITS);
    gate(b,partial,borrow,out[i],0,1,RADIX,PRIME-1,0);
  }
  if (op != SUB) {
    z->d[0] = op == LT ? borrow : invert_bit(b,borrow);
    return;
  }
  for (unsigned i = 0; i < z->len; ++i) {
    Cell v = out[i];
    z->d[i] = fresh_cell(b,borrow.value ? 0 : v.value);
    gate(b,v,borrow,z->d[i],PRIME-1,1,0,PRIME-1,0);
  }
}

/* At most 22 products fit in a column. Even with the largest
   admitted carry, the sum and both sides of the split are below p. */
static void columns(Builder *b, Value *z, const Value *x, const Value *y, int op) {
  if (z->len == 1) {
    z->d[0] = op == MUL ? mul_cell(b,x->d[0],y->d[0]) : sum(b,x->d[0],y->d[0]);
    return;
  }
  Cell carry = zero;
  for (unsigned i = 0; i < z->len; ++i) {
    Cell col = carry;
    if (op == ADD) col = sum(b,col,sum(b,at_digit(x,i),at_digit(y,i)));
    else {
      for (unsigned j = 0; j <= i && j < x->len; ++j)
        if (i-j < y->len) col = sum(b,col,mul_cell(b,x->d[j],y->d[i-j]));
    }
    z->d[i] = bounded(b,col.value % RADIX,BITS);
    carry = bounded(b,col.value / RADIX,op == ADD ? 1 : 17);
    gate(b,col,z->d[i],carry,0,1,PRIME-1,PRIME-RADIX,0);
  }
  require(b,carry,0);
}

static int operation(Builder *b, Value *values, unsigned i, const Instruction *ins) {
  Value *z = &values[i];
  z->len = digits(ins->high);
  if (ins->op == NUM) {
    literal(b,z,ins->high,ins->high,0);
    return b->ok;
  }
  if ((unsigned)ins->a >= i || (unsigned)ins->b >= i) return 0;
  const Value *x = &values[ins->a], *y = &values[ins->b];
  switch (ins->op) {
    case ADD: case MUL: columns(b,z,x,y,ins->op); break;
    case SUB:
      if (z->len != x->len) return 0;
      subtract(b,z,x,y,SUB);
      break;
    case LT: case LE:
      if (z->len != 1) return 0;
      if (ins->op == LT) subtract(b,z,x,y,LT);
      else subtract(b,z,y,x,LE);
      break;
    case EQN: {
      if (z->len != 1) return 0;
      unsigned n = x->len > y->len ? x->len : y->len;
      for (unsigned j = 0; j < n; ++j) {
        Cell same = is_zero(b,diff(b,at_digit(x,j),at_digit(y,j)));
        z->d[0] = j ? mul_cell(b,z->d[0],same) : same;
      }
      break;
    }
    case BOOL_ELIM: {
      if ((unsigned)ins->c >= i || x->len != 1) return 0;
      const Value *no = &values[ins->c];
      for (unsigned j = 0; j < z->len; ++j) {
        Cell alt = at_digit(no,j);
        Cell delta = diff(b,at_digit(y,j),alt);
        z->d[j] = sum(b,alt,mul_cell(b,x->d[0],delta));
      }
      break;
    }
    default: return 0;
  }
  return b->ok;
}

static int run_graph(Builder *b, const Entry *e, const uint64_t *args, unsigned hidden,
                     const Cell *bits, Value *shared, Value *result) {
  if (e->arity > MAX_ARGS || e->count > MAX_IR || e->arity > e->count ||
      (unsigned)e->result >= e->count || (hidden >> e->arity)) return 0;
  Value values[MAX_IR];
  for (unsigned i = 0; i < e->arity; ++i) {
    const Instruction *ins = &e->code[i];
    if (ins->op != VAR) return 0;
    if (bits) {
      if (ins->kind != BOOL) return 0;
      values[i].len = 1;
      values[i].d[0] = bits[i];
    } else {
      int secret = (hidden >> i) & 1u;
      if ((secret && (ins->kind != NAT || compare(ins->high,number(UINT64_MAX)))) ||
          (!secret && compare(number(args[i]),ins->high) > 0)) return 0;
      if (shared && shared[i].len) {
        if (ins->kind != NAT || shared[i].len != digits(ins->high)) return 0;
        values[i] = shared[i];
      } else {
        if (shared) {
          if (ins->kind != NAT) return 0;
          literal(b,&shared[i],number(args[i]),ins->high,secret);
          values[i] = shared[i];
        } else literal(b,&values[i],number(args[i]),ins->high,secret);
      }
    }
  }
  for (unsigned i = e->arity; i < e->count; ++i)
    if (!operation(b,values,i,&e->code[i])) return 0;
  const Value *v = &values[e->result];
  result->len = v->len;
  for (unsigned i = 0; i < v->len; ++i) result->d[i] = v->d[i];
  return b->ok;
}

static int pad(Builder *b) {
  if (!b->ok || b->t->used > MAX_ROWS) return 0;
  unsigned n = MIN_ROWS;
  while (n < b->t->used) n *= 2;
  b->t->n = n;
  /* The zero suffix names wire zero in every column. */
  return 1;
}

static int require_result(Builder *b, const Entry *e, const uint64_t *args,
                          unsigned hidden, Value *shared, uint64_t result) {
  Value v;
  if (!run_graph(b,e,args,hidden,NULL,shared,&v) ||
      compare(number(result),e->code[e->result].high) > 0) return 0;
  for (unsigned i = 0; i < v.len; ++i) require(b,v.d[i],digit(number(result),i));
  return b->ok;
}

int trace_program(Trace *t, const Entry *e, const uint64_t *args,
                  unsigned hidden, uint64_t result) {
  Builder b = {t,1};
  return require_result(&b,e,args,hidden,NULL,result) && pad(&b);
}

int trace_pair(Trace *t, const Entry *node, const Entry *light,
               const uint64_t *args, unsigned hidden, uint64_t first, uint64_t second) {
  Builder b = {t,1};
  Value shared[MAX_ARGS] = {0};
  return node->arity == light->arity &&
         require_result(&b,node,args,hidden,shared,first) &&
         require_result(&b,light,args,hidden,shared,second) && pad(&b);
}

/* A fresh kernel check supplies the ordered tags and observations.
   Enforce the tag semantics even if a guest step is changed. */
int trace_replay(Trace *t, const Entry *e, const unsigned char *records,
                 unsigned count) {
  if (!count || count > MAX_DECISIONS || e->arity != 5 ||
      (unsigned)e->result >= e->count || e->count > MAX_IR ||
      e->code[e->result].kind != BOOL) return 0;
  Builder b = {t,1};
  Cell prior = known(&b,1);
  for (unsigned i = 0; i < count; ++i) {
    unsigned x = records[i];
    if (x >= 16) return 0;
    Cell in[5];
    in[0] = prior;
    for (unsigned j = 1; j <= 4; ++j) in[j] = known(&b,(x >> (4-j)) & 1u);
    require(&b,in[4],(x >> 2) != 1);
    if ((x >> 2) == 2) require(&b,in[3],0);
    Value v;
    if (!run_graph(&b,e,NULL,0,in,NULL,&v) || v.len != 1) return 0;
    prior = v.d[0];
    require(&b,prior,1);
  }
  return pad(&b);
}

int trace_shape(const Trace *t) {
  if (!t->row || t->n < MIN_ROWS || t->n > MAX_ROWS || (t->n & (t->n-1)) ||
      t->used < 2 || t->used > t->n || (t->n > MIN_ROWS && t->used <= t->n/2) ||
      !t->wires || t->wires > 3*t->used) return 0;
  for (unsigned i = 0; i < t->n; ++i) {
    const Row *r = &t->row[i];
    for (unsigned j = 0; j < 5; ++j) {
      if (r->q[j] >= PRIME || (i >= t->used && r->q[j])) return 0;
      if (!i && r->q[j] != (F)(j == 1)) return 0;
    }
    for (unsigned j = 0; j < 3; ++j) {
      if (r->wire[j] >= t->wires) return 0;
      if ((!i || i >= t->used) && r->wire[j]) return 0;
    }
  }
  return 1;
}

F equation(const F *q, const F *v) {
  F z = fp_add(q[4],fp_mul(q[0],fp_mul(v[0],v[1])));
  for (unsigned j = 0; j < 3; ++j) z = fp_add(z,fp_mul(q[j+1],v[j]));
  return z;
}

int trace_satisfied(const Trace *t) {
  if (!trace_shape(t)) return 0;
  F *wires = malloc(t->wires*sizeof *wires);
  if (!wires) return 0;
  for (unsigned i = 0; i < t->wires; ++i) wires[i] = PRIME;
  int ok = 1;
  for (unsigned i = 0; ok && i < t->n; ++i) {
    const Row *r = &t->row[i];
    for (unsigned j = 0; j < 3; ++j) {
      F *w = &wires[r->wire[j]];
      if (*w == PRIME) *w = r->v[j];
      if (*w >= PRIME || *w != r->v[j]) { ok = 0; break; }
    }
    if (ok && equation(r->q,r->v)) ok = 0;
  }
  free(wires);
  return ok;
}
