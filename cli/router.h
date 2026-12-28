#ifndef ISONIC_CLI_ROUTER_H
#define ISONIC_CLI_ROUTER_H

#include "design.h"

/* Places and wires the design in an empty circuit, following the layout rules
   in README.md. Returns 0 after reporting why it can't.

   Every signal pin gets a column of its own next to its IC and every net a row
   below the ICs. Columns are on BOTTOM, rows on TOP, so this always works, no
   matter what is connected to what. Single wires are routed next to the ICs on
   one layer instead if that saves vias and touches nothing else. */
int router_build(const Design *d, Circuit *out);

#endif
