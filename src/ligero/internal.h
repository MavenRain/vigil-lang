#ifndef VIGIL_LIGERO_INTERNAL_H
#define VIGIL_LIGERO_INTERNAL_H

#include "ligero/ligero.h"
#include "stark/internal.h"

/* Fixed VLG1 profile. Row counts include the whole padded suffix. */
enum {
  ELL12 = 256, K12 = 512, HEIGHT12 = 12, N12 = 1 << HEIGHT12,
  T12 = 128, Q12 = K12+ELL12-1, P12 = 2*K12-1,
  RESP12 = K12+Q12+P12, HEAD12 = 64, FIRST12 = HEAD12+4*RESP12,
  GROUPS12 = MAX_ROWS/ELL12, LANES12 = 4*GROUPS12, WIDTH12 = LANES12+3
};

/* Coefficients run from the constant term upwards. Each witness row
   has N12 evaluations on the shifted domain. */
typedef struct {
  F code[LANES12], product[GROUPS12], constant;
  F linear[LANES12][ELL12];
} Weights12;
typedef struct {
  F values[WIDTH12][N12];
  Hash tree[2*N12];
} Grid12;

int encode12(const Trace *t, Grid12 *grid, FILE *rng);
int responses12(const Layout12 *d, const Grid12 *grid,
                const Weights12 *w, F *out);
int messages12(F constant, const F *response);
int opening12(const Layout12 *d, const Weights12 *w, unsigned index,
              const F *column, const F *response);

#endif
