#ifndef ISONIC_CLI_NETCHECK_H
#define ISONIC_CLI_NETCHECK_H

#include "design.h"

/* Which part of a schematic is which part of the design. */
typedef struct {
    int component[DESIGN_MAX_ICS]; /* component id */
    int root[DESIGN_MAX_NETS];     /* net root */
    int terminal[DESIGN_MAX_NETS]; /* wire id of the Input or Output wire, -1 for an internal net */
} Binding;

/* Compares what the wires in the schematic really connect with the design and
   reports every difference. ICs are matched from left to right. Returns 1 if
   they are the same, only then *b is complete. */
int netcheck(const Design *d, Circuit *c, Binding *b);

/* Prints ICs and nets of any schematic. */
void netcheck_print(Circuit *c);

#endif
