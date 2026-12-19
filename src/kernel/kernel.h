/* The proof checker and the executable subset share resolved terms.
   Nodes are immutable except for memoized results of pure operations. */
#ifndef VIGIL_KERNEL_H
#define VIGIL_KERNEL_H

#include "front/parser.h"

enum {
  LIMBS = 8, MAX_ARGS = 16, MAX_ENTRIES = 128, MAX_REC = 1024,
  MAX_DEPTH = 384, MAX_HEIGHT = 1024, MAX_DEFS = 2048,
  MAX_WORK = 8000000, MAX_SIDES = 64, MAX_CASES = 4096,
  VERIFY_LIMIT = 256
};

typedef struct { uint32_t w[LIMBS]; } Wide;
Wide number(uint64_t n);
int compare(Wide a, Wide b);
int plus(Wide *out, Wide a, Wide b);
int times(Wide *out, Wide a, Wide b);
Wide minus_nat(Wide a, Wide b);
void decimal(Wide n, char out[80]);
int word_arg(const char *s, uint64_t *n);
unsigned width(Wide n);

enum {
  BAD, U0, U1, TOP, EMPTY, UNIT, ONE, BOOL, YES, NO, NAT, I, D,
  ZERO_I, ONE_I, FALSITY, TRUTH, END, ATOMS,
  VAR, NUM, LAM, PI, SIG, APP, PAIR, FST, SND, ABSURD, UNIT_ELIM,
  BOOL_ELIM, NAT_REC, SUC, ADD, MUL, SUB, LE, LT, EQN,
  DP, POS, NEG, MEET, JOIN, IS0, IS1, AND, OR, SIDE,
  PATH, PLAM, AT, HCOM, COE,
  GLUE, GLUED, UNGLUE, TRUNC, INC, SQUASH, TR_REC, PARTIAL, GLOBAL, FOLD_APP,
  /* Append after the S3 wire tags. The constants are not atom indices. */
  EV_TYPE, EV_NONE, EV_ADD, EV_SWAP, EV_RETRY, EV_IND,
  SLH_VOTE, SLH_RECOVER
};
typedef struct Node *V;
struct Node {
  short op, count;
  int height;
  unsigned id, mark, absent, cache_epoch;
  uint64_t vars;
  const char *hint;
  V x[6], cache, replacement;
  Wide num;
};

typedef struct { V val, ty; } Typed;
/* The optional store journal records decisions at the elaborator boundary.
   Conversion itself stays in the kernel. A missing record is a refusal. */
enum { INFERRED = 1, CONVERTS, DISTINCT, EXPOSED, GUARD };
typedef struct Note Note;
struct Note {
  int kind;
  V face, left, right;
  Note *next;
};
typedef struct Binding Binding;
struct Binding {
  const char *name;
  int line, col;
  Typed item;
  Binding *outer;
};
typedef struct SlhSlot SlhSlot;
/* Optional syntax annotation for the overloaded literals 0 and 1.
   Only the formatter requests it. Stored terms and graph nodes are unchanged. */
typedef struct {
  unsigned *start;
  unsigned char *mark;
  size_t lines, bytes;
} EndpointMap;
unsigned char *endpoint_at(const EndpointMap *map, const Term *t);
typedef struct {
  Arena arena;
  Diag diag;
  const char *name;
  int line, col, depth;
  unsigned work, serial, pass, verifications, cache_epoch, epoch_verifs, prior_epoch_verifs;
  V atom[ATOMS];
  V restriction;
  V contraction;
  int checking_proof, verify_tainted, hit_prior_cache;
  Binding *env;
  Binding *defs[MAX_DEFS];
  size_t count;
  Note **journal;
  EndpointMap *endpoints;
  SlhSlot *slh_pool;
} K;

void kernel_init(K *k);
void kernel_begin_unit(K *k);
void kernel_flush_verifications(K *k);
int kernel_verifications_ambiguous(const K *k);
V fail(K *k, const char *code, const char *message);
int spend(K *k);
int enter(K *k);
V leave(K *k, V v);
int binder(V v);
V fresh(K *k, const char *hint);
V numeral(K *k, Wide n);
V make(K *k, int op, int count, V a, V b, V c, V d, V e, V f);
#define A(t) (k->atom[t])
#define N1(o,a) make(k,(o),1,(a),NULL,NULL,NULL,NULL,NULL)
#define N2(o,a,b) make(k,(o),2,(a),(b),NULL,NULL,NULL,NULL)
#define N3(o,a,b,c) make(k,(o),3,(a),(b),(c),NULL,NULL,NULL)
#define N4(o,a,b,c,d) make(k,(o),4,(a),(b),(c),(d),NULL,NULL)
#define N5(o,a,b,c,d,e) make(k,(o),5,(a),(b),(c),(d),(e),NULL)
#define N6(o,a,b,c,d,e,f) make(k,(o),6,(a),(b),(c),(d),(e),(f))
#define X(t,i) ((t)->x[i])
V constant(K *k, int op, V dom, V body);
V subst(K *k, V expr, V var, V value);
int occurs(K *k, V expr, V var);
V apply(K *k, V f, V a);
V inst(K *k, V binder_term, V a);
V wh(K *k, V v);
int equal(K *k, V a, V b);
V reduce(K *k, V t);
V stored_fold(K *k, V ty, V init, V step, V count);
V path(K *k, V a, V l, V r);
V at(K *k, V p, V i, V type);
V inverse(K *k, V p, V type);
V cube_step(K *k, V v);
V trunc_box(K *k, V action, V target, V box);
V evidence_step(K *k, V term);
V protocol_step(K *k, V term);
V universe_box(K *k, V r, V s, V cap, V walls);
V throughout(K *k, V i, V phi);
V fiber_type(K *k, V a, V b, V f, V y);
V inverse_law(K *k, V type, V f, V g);
V equiv_type(K *k, V a, V b);
V from_inverse(K *k, V a, V b, V f, V g, V r, V s);
V center_at(K *k, V e, V y);
V contract(K *k, V e, V y, V x, V p);
V retract(K *k, V a, V b, V e);
V dir(K *k, V d, int neg);
V dir_op(K *k, int op, V a, V b);
V face(K *k, V d, int one, int directed);
int dim_equal(K *k, V a, V b);
int under(K *k, V phi, V a, V b);
int same(K *k, V a, V b);
int branch_same(K *k, V a, V b);
V within(K *k, V phi);
int system_ok(K *k, V r, V cap, V walls);
V dim_step(K *k, V t);
int remember(K *k, int kind, V face, V a, V b);
int compare_on(K *k, V face, V a, V b);
int branch_on(K *k, V phi, V a, V b);
V observed_head(K *k, V v);
int kernel_reserved(const char *name);
int parse_declarations(K *k, const char *file, const char *src, size_t size, DeclList *out);
int check_definition(K *k, const Decl *d);
int check_syntax(K *k, const char *file, const char *src, size_t size, DeclList *syntax);
int check_source(K *k, const char *file, const char *src, size_t size);

#endif
