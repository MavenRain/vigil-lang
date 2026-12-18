/* These are transcript operations, independent of the target.
   The header absorb is constant after statement specialization. */
#include "verifier/proof.h"

static void absorb(Code11 *g, unsigned tag, unsigned length) {
  /* Write short prefix words from right to left. A full EVM store
     can clear earlier bytes, never later data in the same block. */
  literal11(g,0); v11_op(g,VP_PUT32,VP_BUFFER+44);
  literal11(g,length); v11_op(g,VP_PUT32,VP_BUFFER+40);
  copy_word(g,VP_BUFFER+8,ADDRESS(STATE11));
  literal11(g,tag); v11_op(g,VP_PUT32,VP_BUFFER+4);
  literal11(g,0x46303156); v11_op(g,VP_PUT32,VP_BUFFER); /* V10F */
  v11_op(g,VP_KECCAK,48+length);
  if (tag == 100) {
    /* Freeze exactly on the first completed block. A spare cell
       receives later hashes. Do the same work even on exhaustion. */
    get(g,USED11); literal11(g,4); op(g,VP_LT);
    literal11(g,32); op(g,VP_MUL); plus_const(g,ADDRESS(SINK11));
    literal11(g,VP_HASH); op(g,VP_COPY);
  } else copy_word(g,ADDRESS(STATE11),VP_HASH);
}

static void begin_block(Code11 *g, unsigned mask) {
  assign(g,OFFSET11,VP_HASH);
  repeat(g,8);
  get(g,OFFSET11); op(g,VP_MEMORY32); literal11(g,mask); op(g,VP_AND); set(g,WORD11);
  inc(g,OFFSET11,4);
}

static void count_if_space(Code11 *g, unsigned limit) {
  get(g,USED11); literal11(g,limit); op(g,VP_LT); op(g,VP_AND);
  get(g,USED11); op(g,VP_ADD); set(g,USED11);
  done_loop(g);
  done_loop(g);
  get(g,USED11); require_constant(g,limit);
}

void v11_draw(Code11 *g) {
  v11_begin(g,FN_DRAW,1);
  assign(g,USED11,0);
  for (unsigned j = 0; j < 4; ++j) assign(g,DRAW11+j,0);
  repeat(g,g->guest->draws);
  absorb(g,100,0);
  begin_block(g,0x7fffffff);
  /* Invalid coordinates and duplicates may write to the next free
     slot. Only a successful draw advances the bounded cursor. */
  indexed(g,DRAW11,USED11,1); get(g,WORD11); op(g,VP_REDUCE); op(g,VP_STORE);
  get(g,WORD11); literal11(g,PRIME); op(g,VP_LT);
  count_if_space(g,4);
  for (unsigned j = 0; j < 4; ++j) {
    parameter(g,0); plus_const(g,32*j); get(g,DRAW11+j); op(g,VP_STORE);
  }
  get(g,DRAW11); get(g,DRAW11+1); op(g,VP_OR);
  get(g,DRAW11+2); op(g,VP_OR); get(g,DRAW11+3); op(g,VP_OR);
  op(g,VP_NOT); op(g,VP_NOT); check(g);
  v11_end(g);
}

static void sample_indices(Code11 *g, unsigned half) {
  assign(g,USED11,0);
  repeat(g,g->guest->blocks);
  absorb(g,102,0);
  begin_block(g,half-1);
  indexed(g,SAMPLE11,USED11,1); get(g,WORD11); op(g,VP_STORE);
  get(g,WORD11); op(g,VP_SEEN); op(g,VP_NOT);
  get(g,WORD11); op(g,VP_MARK);
  count_if_space(g,g->guest->queries);
}

static void draw_at(Code11 *g, unsigned base) {
  v11_call(g,FN_DRAW,ADDRESS(base),0,0);
}

void v11_transcript(Code11 *g) {
  const Protocol *p = &g->spec->protocol;
  assign(g,VP_OK,1);
  for (unsigned i = 0; i < 16; i += 4) {
    literal11(g,i); op(g,VP_INPUT32); require_constant(g,unpack32(p->header+i));
  }
  Hash statement;
  memcpy(statement.b,p->header+16,32);
  v11_hash(g,VP_HASH,statement);
  read_bytes(g,VP_BUFFER,16,32);
  literal11(g,VP_BUFFER); literal11(g,VP_HASH); op(g,VP_SAME); check(g);
  v11_hash(g,ADDRESS(STATE11),p->state);
  v11_hash(g,ADDRESS(ROOT11),g->spec->columns);
  unsigned cursor = HEADER;
  for (unsigned tag = 1; tag <= p->rounds+2; ++tag) {
    read_bytes(g,VP_BUFFER+48,cursor,32);
    copy_word(g,ADDRESS(ROOT11+tag),VP_BUFFER+48);
    cursor += 32;
    absorb(g,tag,32);
    if (tag == T_VALUES) {
      draw_at(g,BETA11);
      draw_at(g,GAMMA11);
    } else if (tag == T_PRODUCT) draw_at(g,ALPHA11);
    else {
      if (tag == T_BOTH)
        for (unsigned j = 0; j < 9; ++j) draw_at(g,MIX11+4*j);
      draw_at(g,ETA11+4*(tag-T_BOTH));
    }
  }
  assign(g,CUR11,cursor);
  v11_decode(g,LAST11,0,4);
  read_bytes(g,VP_BUFFER+48,cursor,16);
  absorb(g,101,16);
  sample_indices(g,p->length/2);
  assign(g,CUR11,cursor+16);
  assign(g,AUX11,p->size);
  assign(g,WHICH11,0);
}
