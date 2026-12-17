/* Tests of the host protocol. Guest laws and edits run separately. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "stark/protocol.h"
#include "store/internal.h"

static int matches(unsigned alg, const char *message, const char *hex) {
  const char alphabet[] = "0123456789abcdef";
  Hasher h;
  Hash digest;
  hash_start(&h,alg);
  for (size_t i = 0; message[i]; ++i) hash_bytes(&h,message+i,1);
  digest = hash_end(&h);
  if (strlen(hex) != 64) return 0;
  for (unsigned i = 0; i < 32; ++i)
    if (alphabet[digest.b[i] >> 4] != hex[2*i] ||
        alphabet[digest.b[i] & 15] != hex[2*i+1]) return 0;
  return 1;
}

static int algebra(void) {
  for (unsigned i = 2; i <= PRIME/i; ++i) if (PRIME%i == 0) return 0;
  if (!matches(H_SHA256,"abc",
      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") ||
      !matches(H_SHA3,"abc",
      "3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532") ||
      !matches(H_KECCAK,"abc",
      "4e03657aea45a94fc7d47ba826c8d667c0d1e6e33a64a036ec44f58fa12d6c45") ||
      !matches(H_KECCAK,"",
      "c5d2460186f7233c927e7db2dcc703c0e500b653ca82273b7bfad8045d85a470"))
    return 0;
  if (fp_pow(GEN,(PRIME-1)/2) != PRIME-1 ||
      fp_pow(GEN,(PRIME-1)/3) == 1 || fp_pow(GEN,(PRIME-1)/5) == 1 ||
      fp_mul(PRIME-1,PRIME-1) != 1 || fp_add(PRIME-1,PRIME-1) != PRIME-2 ||
      fp_sub(0,1) != PRIME-1) return 0;
  Ext u = {0,1,0,0}, v = {0,0,1,0}, z;
  if (!xeq(xmul(u,u),base(GEN)) || !xeq(xmul(v,v),u) ||
      xinv(base(0),&z)) return 0;
  Ext a[64], save[64];
  for (unsigned i = 0; i < 64; ++i) {
    Ext x = {i,PRIME-1-i,7,i*i};
    save[i] = a[i] = x;
    if (!xinv(x,&z) || !xeq(xmul(z,x),base(1))) return 0;
  }
  if (transform(a,0,0) || transform(a,63,0) ||
      !transform(a,64,0) || !transform(a,64,1)) return 0;
  for (unsigned i = 0; i < 64; ++i)
    if (!xeq(a[i],save[i])) return 0;
  return 1;
}

/* A fixed input, its square and an equality to the public result.
   The verifier gets the equations and wiring without witness values. */
static int fixture(Trace *t) {
  if (!trace_begin(t)) return 0;
  Row r[] = {
    {{0,1,0,0,0},{0,0,0},{0,0,0}},
    {{0,1,0,0,PRIME-7},{1,0,0},{7,0,0}},
    {{1,0,0,PRIME-1,0},{1,1,2},{7,7,49}},
    {{0,1,0,0,PRIME-49},{2,0,0},{49,0,0}}
  };
  memcpy(t->row,r,sizeof r);
  t->used = 4;
  t->wires = 3;
  t->n = MIN_ROWS;
  return 1;
}

static int different(const Proof *a, const Proof *b, unsigned start) {
  return a->n == b->n && start <= a->n && 32 <= a->n-start &&
         memcmp(a->bytes+start,b->bytes+start,32) != 0;
}

static int tamper(Trace *t, const Suite *s, Hash claim, Proof *p) {
  unsigned n = p->n;
  unsigned char *b = p->bytes;
  if (n < 4096 || n >= MAX_PROOF || !stark_verify(t,s,claim,b,n) ||
      stark_verify(t,s,claim,b,n-1) || stark_verify(t,s,claim,b,0) ||
      stark_verify(t,s,claim,b,MAX_PROOF+1u)) return 0;
  unsigned char *extended = malloc(n+1u);
  if (!extended) return 0;
  memcpy(extended,b,n);
  extended[n] = 0;
  int bad = stark_verify(t,s,claim,extended,n+1u);
  free(extended);
  if (bad) return 0;
  claim.b[31] ^= 1;
  if (stark_verify(t,s,claim,b,n)) return 0;
  claim.b[31] ^= 1;
  const unsigned spots[] = {0,7,12,32,HEADER,HEADER+32,HEADER+64,
                            HEADER+96,1024,2048,n/2,n-64,n-1};
  for (unsigned i = 0; i < sizeof spots / sizeof spots[0]; ++i) {
    b[spots[i]] ^= 1;
    bad = stark_verify(t,s,claim,b,n);
    b[spots[i]] ^= 1;
    if (bad) return 0;
  }
  /* Keep the transcript and valid openings. Only the public circuit
     changes. Check a result, a copy cycle and a padding constraint. */
  t->row[3].q[4]++;
  bad = stark_verify(t,s,claim,b,n);
  t->row[3].q[4]--;
  t->row[2].wire[0] = 2;
  bad |= stark_verify(t,s,claim,b,n);
  t->row[2].wire[0] = 1;
  t->row[t->n-1].q[4] = 1;
  bad |= stark_verify(t,s,claim,b,n);
  t->row[t->n-1].q[4] = 0;
  return !bad;
}

static int sound(const Suite *s) {
  Hash claim = {{1}};
  Trace t;
  Proof p = {0}, other = {0};
  if (!fixture(&t)) return 0;
  int ok = 0;
  if (!stark_prove(&t,s,claim,&p) || !stark_prove(&t,s,claim,&other) ||
      !different(&p,&other,HEADER) || !different(&p,&other,HEADER+32) ||
      !different(&p,&other,HEADER+64) || !different(&p,&other,HEADER+96))
    goto done;
  free(other.bytes);
  other.bytes = NULL;
  t.row[2].v[0] = 6;
  if (stark_prove(&t,s,claim,&other)) goto done;
  t.row[2].v[0] = 7;
  t.row[t.used].v[0] = 1;
  if (stark_prove(&t,s,claim,&other)) goto done;
  for (unsigned i = 0; i < t.n; ++i)
    for (unsigned j = 0; j < 3; ++j) t.row[i].v[j] = 0;
  ok = tamper(&t,s,claim,&p);
done:
  free(p.bytes);
  free(other.bytes);
  free(t.row);
  return ok;
}

/* Remove the coset shift and reduce modulo X^n-1. The masked
   polynomial must still have the execution values on H. Check
   actual coefficients, independently of the random Merkle salts. */
static int unmask(F *v, const Trace *t, unsigned col) {
  unsigned len = RATE*t->n;
  if (!transform_base(v,len,1)) return 0;
  F step = fp_pow(GEN,PRIME-2), g = 1;
  int nonzero = 0;
  for (unsigned i = 0; i < len; ++i) {
    v[i] = fp_mul(v[i],g);
    g = fp_mul(g,step);
    if (i >= t->n+MASK && v[i]) return 0;
    if (i >= t->n && v[i]) nonzero = 1;
  }
  for (unsigned i = 0; i < MASK; ++i) v[i] = fp_add(v[i],v[i+t->n]);
  if (!nonzero || !transform_base(v,t->n,0)) return 0;
  for (unsigned i = 0; i < t->n; ++i)
    if (v[i] != t->row[i].v[col]) return 0;
  return 1;
}

static int degree(Ext *v, unsigned len, unsigned terms, unsigned low) {
  if (!transform(v,len,1)) return 0;
  int nonzero = 0;
  for (unsigned i = low; i < len; ++i) {
    if (!xeq(v[i],base(0))) {
      if (i >= terms) return 0;
      nonzero = 1;
    }
  }
  return nonzero;
}

static int masks(void) {
  Trace t;
  if (!fixture(&t)) return 0;
  Hash claim = {{0}};
  Protocol p;
  Public pub = {0};
  Columns v = {0};
  FILE *rng = fopen("/dev/urandom","rb");
  int ok = rng && initialize(&p,&t,&production_suite,claim) &&
           selectors(&pub,&t,p.length) && extend(&p,&v,&t,rng) &&
           challenge(&p,T_VALUES) && product_column(&p,&v,&t,&pub,rng) &&
           challenge(&p,T_PRODUCT) && quotient(&p,&v,&pub,rng);
  if (rng && fclose(rng)) ok = 0;
  for (unsigned i = 0; ok && i < 3; ++i) ok = unmask(v.v[i],&t,i);
  if (ok) {
    ok = degree(v.z,p.length,p.n+MASK,p.n) &&
         degree(v.q,p.length,3*p.n+4*MASK-3,0) &&
         degree(v.r,p.length,DEGREE*p.n,DEGREE*p.n-8);
  }
  release_columns(&v);
  release_public(&pub);
  free(t.row);
  return ok;
}

static int example(const Entry *e, uint64_t a, uint64_t b, uint64_t answer, uint64_t wrong) {
  uint64_t inputs[2] = {a,b}, blank[2] = {0,0};
  Trace hidden = {0}, public_view = {0}, plain = {0}, altered = {0};
  int ok = trace_begin(&hidden) && trace_begin(&public_view) && trace_begin(&plain) &&
           trace_begin(&altered) && trace_program(&hidden,e,inputs,3,answer) &&
           trace_program(&public_view,e,blank,3,answer) &&
           trace_program(&plain,e,inputs,0,answer) &&
           trace_program(&altered,e,inputs,3,wrong) && trace_satisfied(&hidden) &&
           trace_satisfied(&plain) && !trace_satisfied(&altered) &&
           hidden.n == public_view.n && hidden.used == public_view.used &&
           hidden.wires == public_view.wires;
  for (unsigned i = 0; ok && i < hidden.n; ++i) {
    const Row *x = &hidden.row[i], *y = &public_view.row[i];
    ok = !memcmp(x->q,y->q,sizeof x->q) && !memcmp(x->wire,y->wire,sizeof x->wire);
  }
  free(hidden.row);
  free(public_view.row);
  free(plain.row);
  free(altered.row);
  return ok;
}

static int limbs(const char *source) {
  K k;
  kernel_init(&k);
  Program program;
  int ok = compile_file(&k,source,&program);
  const Entry *choice = NULL, *carry = NULL;
  if (ok) {
    for (unsigned i = 0; i < program.count; ++i) {
      Entry *e = program.entry[i];
      if (!strcmp(e->name,"fourthChoice10")) choice = e;
      if (!strcmp(e->name,"overSquare10")) carry = e;
    }
  }
  uint64_t top = UINT64_MAX;
  ok = ok && choice && carry && choice->arity == 2 && carry->arity == 2 &&
       example(choice,top,top-1,9,7) && example(choice,top-1,top,7,9) &&
       example(choice,top,top,7,9) && example(choice,0,0,7,9) &&
       example(carry,top,top,5,2) && example(carry,top,0,2,5) &&
       example(carry,4096,4095,5,2) && example(carry,0,0,2,5);
  arena_release(&k.arena);
  return ok;
}

/* Alter only disposable in-memory copies. Both changes preserve
   the schema, column size, revision and all definition records. */
static int changed_copy(sqlite3 *src, const char *column, int offset) {
  sqlite3 *db = NULL;
  int ok = sqlite3_open(":memory:",&db) == SQLITE_OK;
  sqlite3_backup *copy = ok ? sqlite3_backup_init(db,"main",src,"main") : NULL;
  if (copy) {
    ok = sqlite3_backup_step(copy,-1) == SQLITE_DONE;
    if (sqlite3_backup_finish(copy) != SQLITE_OK) ok = 0;
  } else ok = 0;
  Report r = {0};
  char before[KEY_SIZE], after[KEY_SIZE];
  sqlite3_blob *blob = NULL;
  if (ok) ok = execute(db,"PRAGMA trusted_schema=OFF", &r) && store_stamp(db,before,&r);
  if (ok) ok = sqlite3_blob_open(db,"main","executions",column,1,1,&blob) == SQLITE_OK;
  if (ok) {
    unsigned char value;
    if (offset < 0) offset = sqlite3_blob_bytes(blob)-1;
    ok = offset >= 0 && sqlite3_blob_read(blob,&value,1,offset) == SQLITE_OK;
    if (ok) {
      value ^= 1;
      ok = sqlite3_blob_write(blob,&value,1,offset) == SQLITE_OK;
    }
  }
  if (blob && sqlite3_blob_close(blob) != SQLITE_OK) ok = 0;
  if (ok) ok = store_stamp(db,after,&r) && strcmp(before,after) &&
               !store_audit(db,&r) && !strcmp(r.code,"PROOF_INVALID");
  if (db && sqlite3_close(db) != SQLITE_OK) ok = 0;
  return ok;
}

static int snapshot_test(const char *file) {
  sqlite3 *src = NULL;
  int ok = sqlite3_open_v2(file,&src,SQLITE_OPEN_READONLY|SQLITE_OPEN_NOFOLLOW,NULL)
           == SQLITE_OK;
  if (ok) ok = changed_copy(src,"claim",72) && changed_copy(src,"proof",-1);
  if (src && sqlite3_close(src) != SQLITE_OK) ok = 0;
  return ok;
}

int main(int argc, char **argv) {
  if (argc == 3 && !strcmp(argv[1],"snapshot")) {
    if (!snapshot_test(argv[2])) return 7;
    return puts("S10 snapshot mutations refused") >= 0 ? 0 : 8;
  }
  if (argc != 2) return 5;
  if (!algebra()) return 1;
  if (!sound(&production_suite)) return 2;
  if (!masks()) return 3;
  if (!limbs(argv[1])) return 4;
  return puts("S10 field, hashes, masks, bindings, openings and wide arithmetic ok") >= 0 ? 0 : 6;
}
