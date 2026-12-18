/* Compile extension arithmetic as reduced word operations. Fold
   products by v^4 = 31. The other scalar routines use only products
   below 2^62 and sums below 2^32. */
#include "verifier/proof.h"

static void operand(Code11 *g, unsigned p, unsigned i) {
  v11_op(g,VP_EXT_GET,4*p+i);
}

static void extension(Code11 *g, unsigned id) {
  static const unsigned degree[] = {0,2,1,3};
  v11_begin(g,id,3);
  for (unsigned i = 0; i < 4; ++i) {
    if (id == FN_XMUL) {
      unsigned groups = 0;
      for (unsigned carry = 0; carry < 2; ++carry) {
        unsigned terms = 0;
        for (unsigned j = 0; j < 4; ++j) {
          for (unsigned k = 0; k < 4; ++k) {
            if (degree[j]+degree[k] != degree[i]+4*carry) continue;
            operand(g,1,j); operand(g,2,k); op(g,VP_FMUL);
            if (terms++) op(g,VP_FADD);
          }
        }
        if (!terms) continue;
        if (carry) { literal11(g,GEN); op(g,VP_FMUL); }
        if (groups++) op(g,VP_FADD);
      }
    } else {
      operand(g,1,i); operand(g,2,id == FN_SCALE ? 0 : i);
      op(g,id == FN_XADD ? VP_FADD : id == FN_XSUB ? VP_FSUB : VP_FMUL);
    }
    v11_op(g,VP_EXT_SET,i);
  }
  v11_end(g);
}

/* The exponent is public and fixed by the statement dimensions.
   Emit its binary addition chain. Each result stays in the field. */
void v11_power(Code11 *g, unsigned exponent) {
  if (!exponent || exponent >= PRIME) {
    v11_error(g,"invalid constant power");
    return;
  }
  unsigned top = 1;
  while (top <= exponent/2) top *= 2;
  op(g,VP_DUP); set(g,POWER11);
  while (top > 1) {
    top /= 2;
    op(g,VP_DUP); op(g,VP_FMUL);
    if (exponent & top) { get(g,POWER11); op(g,VP_FMUL); }
  }
}

void v11_arithmetic(Code11 *g) {
  extension(g,FN_XADD);
  extension(g,FN_XSUB);
  extension(g,FN_XMUL);
  extension(g,FN_SCALE);
  v11_begin(g,FN_POWER,0);
  assign(g,ACC11,1);
  /* Only the query index is variable. Its range is [0,length/2).
     1 XOR (bit * (x XOR 1)) selects 1 or x without branching. */
  repeat(g,g->spec->protocol.rounds+1);
  get(g,POWER11); literal11(g,1); op(g,VP_XOR);
  get(g,EXPONENT11); literal11(g,1); op(g,VP_AND);
  op(g,VP_MUL); literal11(g,1); op(g,VP_XOR);
  get(g,ACC11); op(g,VP_FMUL); set(g,ACC11);
  get(g,POWER11); get(g,POWER11); op(g,VP_FMUL); set(g,POWER11);
  get(g,EXPONENT11); literal11(g,1); op(g,VP_SHR); set(g,EXPONENT11);
  done_loop(g);
  v11_end(g);
}

/* Each slot has one type and one writer in the field expression.
   Base cells keep three zero high coordinates for the mixed sums. */
static void circuit(Code11 *g, const V11Formula *f, unsigned base, int point) {
  unsigned scalar[V11_ARGUMENTS+V11_TERMS] = {0};
  for (unsigned i = 0; i < f->arguments; ++i)
    scalar[i] = point ? (i < 3 || (i >= 7 && i < 16) || (i >= 19 && i < 24)) :
                        (i == 2 || i == 4);
  for (unsigned i = 0; i < f->count; ++i) {
    const V11Term *t = &f->term[i];
    unsigned dest = f->arguments+i, d = base+4*dest;
    if (t->op > V11_TIMES || t->left >= dest || t->right >= dest ||
        d > VP_REGISTERS-4) {
      v11_error(g,"invalid field term");
      return;
    }
    unsigned a = base+4*t->left, b = base+4*t->right;
    unsigned x = scalar[t->left], y = scalar[t->right];
    if (x && y) {
      scalar[dest] = 1;
      get(g,a); get(g,b);
      op(g,t->op == V11_PLUS ? VP_FADD : t->op == V11_MINUS ? VP_FSUB : VP_FMUL);
      set(g,d);
    } else if (t->op == V11_TIMES && (x || y)) {
      v11_call(g,FN_SCALE,ADDRESS(d),ADDRESS(x ? b : a),ADDRESS(x ? a : b));
    } else {
      unsigned id = t->op == V11_PLUS ? FN_XADD : t->op == V11_MINUS ? FN_XSUB : FN_XMUL;
      v11_call(g,id,ADDRESS(d),ADDRESS(a),ADDRESS(b));
    }
  }
}

static void side_value(Code11 *g, unsigned base, unsigned stride, int swap) {
  get(g,SIDE11);
  if (swap) { get(g,SWAP11); op(g,VP_XOR); }
  literal11(g,stride*32); op(g,VP_MUL); plus_const(g,ADDRESS(base)); op(g,VP_LOAD);
}

#define POINT(i) (POINT11+4*(i))

static void evaluate_point(Code11 *g) {
  const V11Formula *f = &g->guest->point;
  v11_begin(g,FN_POINT,0);
  for (unsigned i = 0; i < 3; ++i) {
    side_value(g,TRACE11+i,3,0); set(g,POINT(i));
  }
  for (unsigned i = 0; i < 4; ++i) {
    side_value(g,Z11+i,4,0); set(g,POINT(3)+i);
    side_value(g,NEXT11+i,4,1); set(g,POINT(4)+i);
    side_value(g,BOTH11+i,8,0); set(g,POINT(5)+i);
    side_value(g,BOTH11+4+i,8,0); set(g,POINT(6)+i);
  }
  for (unsigned i = 0; i < SELECTORS; ++i) {
    side_value(g,PUBLIC11+i,SELECTORS,0); set(g,POINT(7+i));
  }
  literal11(g,1); literal11(g,2); get(g,SIDE11); op(g,VP_MUL);
  op(g,VP_FSUB); get(g,X11); op(g,VP_FMUL); set(g,POINT(15));
  copy_ext(g,POINT(16),BETA11);
  copy_ext(g,POINT(17),GAMMA11);
  copy_ext(g,POINT(18),ALPHA11);
  move(g,POINT(19),VANISH11);
  get(g,POINT(15)); literal11(g,1); op(g,VP_FSUB);
  v11_power(g,PRIME-2); get(g,NORM11); op(g,VP_FMUL); set(g,POINT(20));
  move(g,POINT(21),SHIFT11);
  assign(g,POINT(22),1);
  assign(g,POINT(23),GEN);
  for (unsigned i = 0; i < 9; ++i) copy_ext(g,POINT(24+i),MIX11+4*i);
  circuit(g,f,POINT11,1);
  for (unsigned i = 0; i < 4; ++i) {
    get(g,POINT(f->first)+i); op(g,VP_NOT); check(g);
    indexed(g,FOLD11+i,SIDE11,4); get(g,POINT(f->second)+i); op(g,VP_STORE);
  }
  v11_end(g);
}

void v11_equations(Code11 *g) {
  const V11Formula *f = &g->guest->fold;
  evaluate_point(g);
  v11_begin(g,FN_FOLD,0);
  for (unsigned i = 0; i < 4; ++i) {
    get(g,CHALLENGE11); plus_const(g,32*i); op(g,VP_LOAD);
    set(g,WEIGHT11+i);
  }
  inc(g,CHALLENGE11,128);
  assign(g,FOLD11+16,HALF);
  circuit(g,f,FOLD11,0);
  copy_ext(g,EXPECT11,FOLD11+4*f->first);
  v11_end(g);
}
