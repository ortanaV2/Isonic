#ifndef ISONIC_CLI_TESTBENCH_H
#define ISONIC_CLI_TESTBENCH_H

#include "netcheck.h"

/* Loads the schematic again as if the supply had just been switched on, so that
   latches, counters and RAMs start with other contents. Returns NULL if that
   fails. */
typedef Circuit *(*PowerUp)(void *user);

/* Runs the tests of the design with Isonic's own simulation and reports
   failures along with everything its diagnostics find. The test language is
   documented in README.md. */
void testbench_run(const Design *d, const Binding *b, PowerUp power_up, void *user);

#endif
