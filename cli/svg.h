#ifndef ISONIC_CLI_SVG_H
#define ISONIC_CLI_SVG_H

#include "../src/circuit.h"

/* Draws the schematic with Isonic's colors. Returns 0 if the file can't be written. */
int svg_write(const Circuit *c, const char *path);

#endif
