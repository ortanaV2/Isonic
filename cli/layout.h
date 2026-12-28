#ifndef ISONIC_CLI_LAYOUT_H
#define ISONIC_CLI_LAYOUT_H

#include "../src/circuit.h"

/* The layers of a new schematic, see circuit_init. */
enum { LAYER_TOP = 0, LAYER_GND = 1, LAYER_POWER = 2, LAYER_BOTTOM = 3 };

/* Finds the places where two different nets would touch on a real board. Most
   of them mean nothing to Isonic itself: wires on the same layer that merely
   cross aren't connected there. Calls found for each one, up to a limit, and
   returns how many there are. a and b are the net roots, see
   circuit_wire_net_root. */
typedef void (*ShortFound)(void *user, const char *what, int x, int y, int a, int b);
int layout_find_shorts(Circuit *c, ShortFound found, void *user);

/* Position of the lowest IC edge (y grows downwards). */
int layout_ic_bottom(const Circuit *c);

/* Which net roots a ground or power plane feeds: LAYER_ROLE_NORMAL if none. */
LayerRole layout_net_role(Circuit *c, int root);

/* Checks the layout against the rules in README.md and reports violations. A
   circuit of several sections has to be checked one section at a time, see
   layout_keep_section. */
void layout_check(Circuit *c);

/* Removes everything outside the section. Returns 0 if there is none with that
   label. */
int layout_keep_section(Circuit *c, const char *label);

int layout_net_has_pin(Circuit *c, int root);

/* "U5 SN74HC08N.1A" style name of some pin on the net, for messages. */
void layout_describe_net(Circuit *c, int root, char *out, size_t cap);

#endif
