#include "verifier/proof.h"

/* Canonical field encodings only. Reduce malformed coordinates as
   well so the arithmetic preconditions hold on the rejection path. */
void v11_decode(Code11 *g, unsigned reg, unsigned offset, unsigned words) {
  if (offset > 32 || words > 16 || reg > VP_REGISTERS-words) {
    v11_error(g,"invalid field vector");
    return;
  }
  for (unsigned i = 0; i < words; ++i) {
    get(g,CUR11); plus_const(g,offset+4*i); op(g,VP_INPUT32);
    op(g,VP_DUP); literal11(g,PRIME); op(g,VP_LT); check(g);
    op(g,VP_REDUCE); set(g,reg+i);
  }
}

static void leaf_hash(Code11 *g, unsigned alg, unsigned width) {
  get(g,HEAP11); v11_op(g,VP_PUT32,VP_BUFFER+12);
  get(g,HALF11); v11_op(g,VP_PUT32,VP_BUFFER+8);
  get(g,TAG11); v11_op(g,VP_PUT32,VP_BUFFER+4);
  literal11(g,0x4c303156); v11_op(g,VP_PUT32,VP_BUFFER);
  v11_op(g,alg,width+16);
}

static void sibling_path(Code11 *g, unsigned alg, unsigned depth) {
  /* Siblings replace bytes 16 through 79. The domain, tag and leaf
     count survive every step. Only the heap index changes. */
  literal11(g,0x4e303156); v11_op(g,VP_PUT32,VP_BUFFER);
  repeat(g,depth);
  literal11(g,VP_BUFFER+48);
  get(g,HEAP11); literal11(g,1); op(g,VP_AND); literal11(g,5); op(g,VP_SHL);
  op(g,VP_DUP); plus_const(g,VP_BUFFER+16); literal11(g,VP_HASH); op(g,VP_COPY);
  op(g,VP_SUB);
  get(g,CUR11); v11_op(g,VP_READ,32); inc(g,CUR11,32);
  get(g,HEAP11); literal11(g,1); op(g,VP_SHR); op(g,VP_DUP); set(g,HEAP11);
  v11_op(g,VP_PUT32,VP_BUFFER+12);
  v11_op(g,alg,80);
  done_loop(g);
}

static void opening(Code11 *g, unsigned dest, unsigned width, unsigned alg, unsigned depth) {
  unsigned salt = dest == PUBLIC11 ? 0 : 32;
  v11_decode(g,dest,salt,(width-salt)/4);
  get(g,HALF11); get(g,INDEX11); op(g,VP_ADD); set(g,HEAP11);
  literal11(g,VP_BUFFER+16); get(g,CUR11); v11_op(g,VP_READ,width); inc(g,CUR11,width);
  leaf_hash(g,alg,width);
  sibling_path(g,alg,depth);
  literal11(g,VP_HASH); indexed(g,ROOT11,TAG11,1); op(g,VP_SAME); check(g);
}

static void layer(Code11 *g) {
  v11_begin(g,FN_LAYER,1);
  get(g,HALF11); literal11(g,1); op(g,VP_SHR); set(g,HALF11);
  get(g,INDEX11); get(g,HALF11); op(g,VP_LT); op(g,VP_NOT); set(g,SIDE11);
  get(g,INDEX11); get(g,HALF11); literal11(g,1); op(g,VP_SUB); op(g,VP_AND); set(g,INDEX11);
  inc(g,TAG11,1);
  opening(g,FOLD11,64,VP_KECCAK,0);
  for (unsigned i = 0; i < 4; ++i) {
    indexed(g,FOLD11+i,SIDE11,4); op(g,VP_LOAD);
    get(g,EXPECT11+i); op(g,VP_EQ); check(g);
  }
  /* The next domain squares x. Its representative can be -x^2. */
  get(g,INVERSE11); get(g,INVERSE11); op(g,VP_FMUL);
  literal11(g,1); get(g,SIDE11); literal11(g,2); op(g,VP_MUL);
  op(g,VP_FSUB); op(g,VP_FMUL); set(g,INVERSE11);
  call0(g,FN_FOLD);
  v11_end(g);
}

static void points(Code11 *g, const Protocol *p) {
  unsigned n = p->n;
  assign(g,POWER11,fp_pow(GEN,(PRIME-1)/p->length));
  move(g,EXPONENT11,ORIGINAL11); call0(g,FN_POWER);
  get(g,ACC11); literal11(g,GEN); op(g,VP_FMUL); set(g,X11);
  get(g,X11); v11_power(g,n); literal11(g,1); op(g,VP_FSUB); set(g,VANISH11);
  get(g,VANISH11); op(g,VP_NOT); op(g,VP_NOT); check(g);
  get(g,VANISH11); literal11(g,fp_pow(n,PRIME-2)); op(g,VP_FMUL); set(g,NORM11);
  /* The shift exponent is even. It is the same on both sides. */
  get(g,X11); v11_power(g,DEGREE*n-(n+MASK)); set(g,SHIFT11);
  assign(g,SIDE11,0); call0(g,FN_POINT);
  assign(g,SIDE11,1); call0(g,FN_POINT);
}

static void folds(Code11 *g, const Protocol *p) {
  get(g,X11); v11_power(g,PRIME-2); set(g,INVERSE11);
  assign(g,CHALLENGE11,ADDRESS(ETA11));
  assign(g,TAG11,T_BOTH);
  call0(g,FN_FOLD);
  for (unsigned j = 1; j < p->rounds; ++j)
    v11_call(g,FN_LAYER,p->rounds+1-j,0,0);
  for (unsigned i = 0; i < 4; ++i) {
    get(g,EXPECT11+i); get(g,LAST11+i); op(g,VP_EQ); check(g);
  }
}

static void query(Code11 *g, unsigned action) {
  const Protocol *p = &g->spec->protocol;
  unsigned half = p->length/2, depth = p->rounds+1;
  switch (action) {
    case V11_READ_T:
      assign(g,TAG11,T_VALUES);
      opening(g,TRACE11,56,VP_SHA,depth);
      break;
    case V11_READ_Z:
      assign(g,TAG11,T_PRODUCT);
      opening(g,Z11,64,VP_SHA,depth);
      break;
    case V11_READ_NEXT:
      get(g,INDEX11); plus_const(g,RATE); set(g,INDEX11);
      get(g,INDEX11); literal11(g,half); op(g,VP_LT); op(g,VP_NOT); set(g,SWAP11);
      get(g,INDEX11); literal11(g,half-1); op(g,VP_AND); set(g,INDEX11);
      opening(g,NEXT11,64,VP_SHA,depth);
      move(g,INDEX11,ORIGINAL11);
      break;
    case V11_READ_Q:
      assign(g,TAG11,T_BOTH);
      opening(g,BOTH11,96,VP_SHA,depth);
      break;
    case V11_READ_PUBLIC:
      move(g,SAVED11,CUR11);
      move(g,CUR11,AUX11);
      assign(g,TAG11,0);
      opening(g,PUBLIC11,64,VP_KECCAK,depth);
      move(g,AUX11,CUR11);
      move(g,CUR11,SAVED11);
      break;
    case V11_EQUATIONS: points(g,p); break;
    case V11_FRI: folds(g,p); break;
    default: v11_error(g,"unknown opening action");
  }
}

void v11_execution(Code11 *g) {
  const Protocol *p = &g->spec->protocol;
  if (p->rounds < 2 || p->rounds > MAX_LAYERS || p->n < MIN_ROWS ||
      p->n > MAX_ROWS || p->length != RATE*p->n || (1u<<(p->rounds+1)) != p->length/2 ||
      g->spec->size > V11_LIMIT) {
    v11_error(g,"unsupported VST1 dimensions");
    return;
  }
  v11_arithmetic(g);
  v11_draw(g);
  v11_equations(g);
  layer(g);
  v11_begin(g,FN_QUERY,0);
  assign(g,HALF11,p->length/2);
  indexed(g,SAMPLE11,WHICH11,1); op(g,VP_LOAD); set(g,INDEX11);
  move(g,ORIGINAL11,INDEX11);
  inc(g,WHICH11,1);
  for (unsigned i = 0; i < V11_ACTIONS; ++i) query(g,g->guest->action[i]);
  v11_end(g);
  v11_begin(g,FN_MAIN,0);
  v11_transcript(g);
  repeat(g,g->guest->queries);
  call0(g,FN_QUERY);
  done_loop(g);
  get(g,CUR11); require_constant(g,p->size);
  get(g,AUX11); require_constant(g,g->spec->size);
  get(g,VP_OK); op(g,VP_RETURN);
  v11_end(g);
}
