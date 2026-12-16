#include <string.h>

#include "kernel/kernel.h"

/* The invalid node is absorbing. It makes even the error branches safe to
   traverse. No invalid node is used for evidence or evaluation. */
static struct Node invalid = {
  .op = BAD, .hint = "?",
  .x = {&invalid, &invalid, &invalid, &invalid, &invalid, &invalid}
};

V fail(K *k, const char *code, const char *message) {
  diag_fail(&k->diag, code, k->name, "%d:%d: %s", k->line, k->col, message);
  return &invalid;
}

int spend(K *k) {
  if (k->diag.set) return 0;
  if (k->work < MAX_WORK) {
    k->work++;
    return 1;
  }
  fail(k, "CHECK_WORK", "kernel work limit exceeded");
  return 0;
}

int enter(K *k) {
  if (!spend(k)) return 0;
  if (k->depth >= MAX_DEPTH) {
    fail(k, "CHECK_DEPTH", "kernel stack depth exceeded");
    return 0;
  }
  k->depth++;
  return 1;
}

V leave(K *k, V v) {
  k->depth--;
  return k->diag.set ? &invalid : v;
}

int binder(V v) {
  return v->op == LAM || v->op == PI || v->op == SIG || v->op == PLAM;
}

V make(K *k, int op, int count, V a, V b, V c, V d, V e, V f) {
  V args[6] = {a,b,c,d,e,f};
  if (!spend(k)) return &invalid;
  if (count < 0 || count > 6 || (op == GLOBAL && count != 1))
    return fail(k, "CORE_NODE", "invalid arity");
  V v = arena_alloc(&k->arena, sizeof *v);
  if (!v) return fail(k, "CHECK_MEMORY", "kernel arena exhausted");
  v->op = op;
  v->count = count;
  v->hint = "_";
  v->id = ++k->serial;
  for (int i = 0; i < 6; ++i) {
    V child = i < count ? args[i] : &invalid;
    v->x[i] = child;
    if (i >= count) continue;
    if (!child || child->op == BAD) return fail(k, "CORE_NODE", "missing child");
    if (op == GLOBAL) {
      if (child->height > MAX_HEIGHT) return fail(k, "CHECK_DEPTH", "term height exceeded");
      v->height = child->height;
      continue;
    }
    if (child->height >= MAX_HEIGHT) return fail(k, "CHECK_DEPTH", "term height exceeded");
    if (v->height <= child->height) v->height = child->height + 1;
    v->vars |= child->vars;
  }
  return v;
}

void kernel_init(K *k) {
  memset(k, 0, sizeof *k);
  k->cache_epoch = 1;
  arena_init(&k->arena, (size_t)256 << 20);
  diag_init(&k->diag);
  A(BAD) = &invalid;
  for (int i = 1; i < ATOMS; ++i)
    A(i) = make(k, i, 0, NULL, NULL, NULL, NULL, NULL, NULL);
}

void kernel_begin_unit(K *k) {
  if (k->epoch_verifs >= VERIFY_LIMIT) {
    k->cache_epoch++;
    k->epoch_verifs = 0;
  }
  k->verifications = 0;
  k->prior_epoch_verifs = k->epoch_verifs;
  k->hit_prior_cache = 0;
}

void kernel_flush_verifications(K *k) {
  if (k->epoch_verifs) {
    k->cache_epoch++;
    k->epoch_verifs = 0;
  }
  k->verifications = 0;
  k->prior_epoch_verifs = 0;
  k->hit_prior_cache = 0;
}

int kernel_verifications_ambiguous(const K *k) {
  return k->hit_prior_cache &&
         k->prior_epoch_verifs + k->verifications > VERIFY_LIMIT;
}

V fresh(K *k, const char *hint) {
  V v = make(k, VAR, 0, NULL, NULL, NULL, NULL, NULL, NULL);
  if (v->op == VAR) {
    v->hint = hint ? hint : "_";
    v->vars = UINT64_C(1) << (v->id % 64);
  }
  return v;
}

V numeral(K *k, Wide n) {
  V v = make(k, NUM, 0, NULL, NULL, NULL, NULL, NULL, NULL);
  if (v->op == NUM) v->num = n;
  return v;
}

V constant(K *k, int op, V dom, V body) {
  return N3(op, fresh(k, NULL), dom, body);
}

/* Children predate their parent. The work bound prevents id reuse.
   Cache only a proved absence. Shared proofs may contain the same
   subterm under many binders. */
static int absent(V expr, V var) {
  return var->id > expr->id || !(expr->vars & var->vars) ||
         expr->absent == var->id;
}

int occurs(K *k, V expr, V var) {
  if (expr->op == GLOBAL || absent(expr,var)) return 0;
  if (expr == var) return 1;
  if (!enter(k)) return 1;
  int hit = 0;
  if (binder(expr)) {
    hit = occurs(k, X(expr,1), var) ||
          (X(expr,0) != var && occurs(k, X(expr,2), var));
  } else {
    for (int i = 0; i < expr->count && !hit; ++i)
      hit = occurs(k, X(expr,i), var);
  }
  k->depth--;
  if (!hit && !k->diag.set) expr->absent = var->id;
  return hit;
}

/* A substitution pass is keyed by the identity of both the binder and
   the replacement. The bit mask only rules out occurrences. A collision
   always visits the actual variables. */
static V replace(K *k, V t, V var, V value, unsigned pass) {
  if (t == var) return value;
  if (t->op == GLOBAL || absent(t,var) || !t->count) return t;
  if (t->mark == pass) return t->replacement;
  if (!enter(k)) return A(BAD);
  V x[6];
  for (int i = 0; i < 6; ++i) x[i] = t->x[i];
  if (binder(t)) {
    x[1] = replace(k, x[1], var, value, pass);
    if (x[0] != var) {
      if (occurs(k, value, x[0])) {
        V u = fresh(k, x[0]->hint);
        x[2] = subst(k, x[2], x[0], u);
        x[0] = u;
      }
      x[2] = replace(k, x[2], var, value, pass);
    }
  } else {
    for (int i = 0; i < t->count; ++i)
      x[i] = replace(k, x[i], var, value, pass);
  }
  V v = t;
  for (int i = 0; i < t->count; ++i) {
    if (x[i] != t->x[i]) {
      v = make(k, t->op, t->count, x[0], x[1], x[2], x[3], x[4], x[5]);
      break;
    }
  }
  t->mark = pass;
  t->replacement = v;
  return leave(k, v);
}

V subst(K *k, V expr, V var, V value) {
  if (!spend(k)) return A(BAD);
  return replace(k, expr, var, value, ++k->pass);
}

V inst(K *k, V t, V a) {
  return subst(k, X(t,2), X(t,0), a);
}

V apply(K *k, V f, V a) {
  return f->op == LAM ? inst(k, f, a) : N2(APP, f, a);
}

V wh(K *k, V v) {
  if (k->diag.set) return A(BAD);
  if (!v->count) return v;
  if (v->cache && (!v->cache_epoch || v->cache_epoch == k->cache_epoch)) {
    if (v->cache_epoch) {
      k->verify_tainted = 1;
      if (k->prior_epoch_verifs) k->hit_prior_cache = 1;
    }
    return v->cache;
  }
  if (!enter(k)) return A(BAD);
  int saved = k->verify_tainted;
  k->verify_tainted = 0;
  V r = reduce(k, v);
  if (r != v) r = wh(k, r);
  int hit = k->verify_tainted;
  k->verify_tainted = saved || hit;
  if (!k->diag.set) {
    v->cache = r;
    v->cache_epoch = hit ? k->cache_epoch : 0;
  }
  return leave(k, r);
}
