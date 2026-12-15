/* The two coordinates of a directed name are independent atoms.
   A directed substitution replaces the single name, before projection. */
#include "kernel/kernel.h"

V dir(K *k, V d, int neg) {
  d = wh(k, d);
  return d->op == DP ? X(d,neg) : N1(neg ? NEG : POS, d);
}

V dir_op(K *k, int op, V a, V b) {
  V p = N2(op, dir(k,a,0), dir(k,b,0));
  V n = N2(op == MEET ? JOIN : MEET, dir(k,a,1), dir(k,b,1));
  return N2(DP,p,n);
}

V face(K *k, V d, int one, int directed) {
  if (!directed) return N1(one ? IS1 : IS0, d);
  V p = N1(one ? IS1 : IS0, dir(k,d,0));
  V n = N1(one ? IS0 : IS1, dir(k,d,1));
  return N2(AND,p,n);
}

/* Enumerate just the required equations. A free name remains open.
   In particular, (i=0) or (i=1) need not hold. Each split is on a
   connective, never a case distinction on an unconstrained name. */
typedef struct Goal Goal;
struct Goal { V term; int want; const Goal *rest; };
typedef struct Fix Fix;
struct Fix { V var; int projection, bit; const Fix *prev; };
typedef struct {
  V left, right;
  unsigned count;
} Test;

static V restrict_term(K *k, V t, const Fix *f) {
  for (; f && !k->diag.set; f = f->prev) {
    V val = A(f->bit ? ONE_I : ZERO_I);
    if (f->projection == POS) val = N2(DP,val,N1(NEG,f->var));
    if (f->projection == NEG) val = N2(DP,N1(POS,f->var),val);
    t = subst(k,t,f->var,val);
  }
  return t;
}

static int visit(K *k, const Goal *g, const Fix *f, Test *check);

static int solve(K *k, const Goal *g, const Fix *f, Test *check) {
  if (!g) {
    if (!check) return 0; /* A countermodel. */
    if (++check->count > MAX_CASES) {
      fail(k,"FACE_LIMIT","too many compatible face intersections");
      return 0;
    }
    V a = restrict_term(k,check->left,f);
    V b = restrict_term(k,check->right,f);
    return equal(k,a,b);
  }
  V t = wh(k,g->term);
  int bit = g->want;
  if (k->diag.set) return 0;
  if (t->op == FALSITY) return 1;
  if (t->op == TRUTH) return visit(k,g->rest,f,check);
  if (t->op == IS0 || t->op == IS1) {
    Goal sub = {X(t,0), t->op == IS1, g->rest};
    return visit(k,&sub,f,check);
  }
  if (t->op == MEET || t->op == JOIN || t->op == AND || t->op == OR) {
    int split = t->op == OR || (t->op == JOIN && bit) || (t->op == MEET && !bit);
    Goal b = {X(t,1),bit,g->rest};
    Goal a = {X(t,0),bit,split ? g->rest : &b};
    return visit(k,&a,f,check) && (!split || visit(k,&b,f,check));
  }
  if (t->op == ZERO_I || t->op == ONE_I)
    return (t->op == ONE_I) != bit || visit(k,g->rest,f,check);
  V var = t->op == VAR ? t : X(t,0);
  if ((t->op != VAR && t->op != POS && t->op != NEG) || var->op != VAR) {
    fail(k,"DIM_KIND","expected a dimension name or connection");
    return 0;
  }
  for (const Fix *a = f; a; a = a->prev) {
    if (a->var == var && a->projection == t->op)
      return a->bit != bit || visit(k,g->rest,f,check);
  }
  Fix a = {var,t->op,bit,f};
  return visit(k,g->rest,&a,check);
}

static int visit(K *k, const Goal *g, const Fix *f, Test *check) {
  if (!enter(k)) return 0;
  int ok = solve(k,g,f,check);
  k->depth--;
  return ok && !k->diag.set;
}

/* Lattice order is implication between positive formulas. A mismatch
   has a prime filter separating the two finite lattice expressions. */
static int leq(K *k, V a, V b) {
  Goal no = {b,0,NULL}, yes = {a,1,&no};
  return visit(k,&yes,NULL,NULL);
}

int dim_equal(K *k, V a, V b) {
  if (a == b) return 1;
  if (a->op == DP || b->op == DP)
    return dim_equal(k,dir(k,a,0),dir(k,b,0)) &&
           dim_equal(k,dir(k,a,1),dir(k,b,1));
  return leq(k,a,b) && leq(k,b,a);
}

int under(K *k, V phi, V a, V b) {
  Test test = {a,b,0};
  Goal face_goal = {phi,1,NULL};
  return visit(k,&face_goal,NULL,&test);
}

/* Only the elaborator uses an ambient restriction. Reduction and its
   memo table are context independent. */
V within(K *k, V phi) {
  return k->restriction ? N2(AND,k->restriction,phi) : phi;
}

int compare_on(K *k, V phi, V a, V b) {
  int ok = phi ? under(k,phi,a,b) : equal(k,a,b);
  return ok && remember(k,CONVERTS,phi,a,b);
}

int branch_on(K *k, V phi, V a, V b) {
  int ok = phi ? under(k,phi,a,b) : equal(k,a,b);
  return remember(k,ok ? GUARD : DISTINCT,phi,a,b) && ok;
}

int same(K *k, V a, V b) {
  return compare_on(k,k->restriction,a,b);
}

int branch_same(K *k, V a, V b) {
  return branch_on(k,k->restriction,a,b);
}

int system_ok(K *k, V r, V cap, V walls) {
  V j = fresh(k,"tube");
  for (V s = walls; s->op == SIDE; s = X(s,2)) {
    if (!compare_on(k,within(k,X(s,0)),apply(k,X(s,1),r),cap)) {
      fail(k,"FACE_CAP","tube at the starting dimension disagrees with the cap");
      return 0;
    }
    for (V t = X(s,2); t->op == SIDE; t = X(t,2)) {
      V meet = N2(AND,X(s,0),X(t,0));
      if (!compare_on(k,within(k,meet),apply(k,X(s,1),j),apply(k,X(t,1),j))) {
        fail(k,"FACE_OVERLAP","tube values disagree on a shared face");
        return 0;
      }
    }
  }
  return !k->diag.set;
}

V dim_step(K *k, V t) {
  V l = wh(k,X(t,0));
  if (t->op == POS || t->op == NEG) {
    if (l->op == DP) return X(l,t->op == NEG);
    return l == X(t,0) ? t : N1(t->op,l);
  }
  if (t->op == IS0 || t->op == IS1) {
    if (l->op == ZERO_I || l->op == ONE_I)
      return A(((l->op == ONE_I) == (t->op == IS1)) ? TRUTH : FALSITY);
    return t;
  }
  V r = wh(k,X(t,1));
  int lattice = t->op == MEET || t->op == JOIN;
  V low = A(lattice ? ZERO_I : FALSITY);
  V high = A(lattice ? ONE_I : TRUTH);
  int conjunction = t->op == MEET || t->op == AND;
  V zero = conjunction ? low : high;
  V unit = conjunction ? high : low;
  if (l == zero || r == zero) return zero;
  if (l == unit) return r;
  if (r == unit || l == r) return l;
  if (t->op == AND) {
    Goal b = {r,1,NULL}, a = {l,1,&b};
    if (visit(k,&a,NULL,NULL)) return A(FALSITY);
  }
  return t;
}
