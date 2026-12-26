#ifndef ISONIC_SIM_H
#define ISONIC_SIM_H

#include "circuit.h"

/* Simulates the next frame: 1/60 s, signal change by signal change, with the
   delays from ic_timing.c. Changes last only nanoseconds, so what a toggled
   Input wire sets off is over by the end of the frame unless something keeps
   running by itself. Call once per frame. */
void sim_step(Circuit *circuit);

/* Something went wrong between two frames that a real board may do as well,
   e.g. a glitch opened a latch. Stays until the circuit is edited, since the
   signals look perfectly normal again right afterwards. */
typedef struct {
    int is_error;                /* 1 = data was lost or may be wrong now, 0 = nothing was lost this time */
    int component_id, pin_index; /* where */
    char summary[32];
    char detail[256];
} SimFinding;

int sim_finding_count(void);
const SimFinding *sim_finding(int index);

#endif
