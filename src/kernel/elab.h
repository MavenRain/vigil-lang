#ifndef VIGIL_ELAB_H
#define VIGIL_ELAB_H
#include "kernel/kernel.h"

Typed typed(V term, V type);
Typed reject(K *k, const char *code, const char *message);
Typed elab(K *k, const Term *source, V expected);
V expose(K *k, V type);
V check_at(K *k, const Term *source, V type);
Typed type_of(K *k, const Term *source);
Typed motive(K *k, const Term *source, V domain);
Typed cube_form(K *k, const char *name, const Term **args, V expected);
Typed evidence_form(K *k, int op, const Term **args);
Typed protocol_form(K *k, int op, const Term **args);
int signature_literal(const char *name);
Typed decode_signature(K *k, const char *name);

#endif
