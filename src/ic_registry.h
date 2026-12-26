#ifndef ISONIC_IC_REGISTRY_H
#define ISONIC_IC_REGISTRY_H

#include "types.h"

typedef struct {
    int pin_number;         /* 1-based, matches real datasheet numbering. The array holding these
                                must stay ordered by ascending pin_number starting at 1 - side and
                                position on the body are derived from it, not authored (see
                                ic_dip_body_size below), so this has to reflect the real physical
                                pinout for the body to come out correct. */
    const char *name;       /* e.g. "1A", "VCC" */
    PinDirection direction;
    /* Trailing field, defaults to 0 (not decorative) for every existing
       positional initializer like { 1, "1A", PIN_INPUT } - only ICs that
       need to mark a pin decorative add a 4th value. Set 1 for a real,
       genuine pin that this simulator deliberately never wires up
       functionally (e.g. TC74HC373APF's OE, TLC555's CONT - see their
       eval() comments) so the floating-pin warning doesn't flag it: leaving
       it unconnected is correct here, not a mistake, since nothing in the
       simulation ever reads it. */
    int decorative;
    /* for the check in diagnostics.c, 0 for every other pin: */
    int is_clock;    /* clock input of a counter */
    int not_a_clock; /* an output that can pulse between two clock edges (RCO) */
} IC_PinDef;

#define IC_MEMORY_MAX_ADDRESS_BITS 15

/* What a memory IC holds, see ic_memory.h. */
typedef struct {
    int size;         /* bytes, 1 << address_bits */
    int address_bits;
    int address_pins[IC_MEMORY_MAX_ADDRESS_BITS]; /* pin numbers of A0, A1, ... */
    int is_ram;       /* starts with random contents instead of erased */
} IC_MemoryDef;

#define IC_INFO_MAX_FEATURES 4

/* What the info card in the Components dropdown says about an IC, see
   ic_card.h. The figures are from the datasheet, delays under the same
   conditions as in ic_timing.c. */
typedef struct {
    const char *kind;                           /* e.g. "Quad 2-input AND gate" */
    const char *features[IC_INFO_MAX_FEATURES]; /* two to four, unused ones stay NULL */
    const char *usage;                          /* what it's typically used for */
    const char *replaced_by;                    /* name of the newer IC if this one is obsolete, else NULL */
    const char *product_url;                    /* product page at DigiKey Austria */
} IC_Info;

typedef struct IC_Def {
    const char *name;             /* unique registry key, e.g. "SN74HC08N" */
    int pin_count;
    const IC_PinDef *pins;        /* static array, length == pin_count, ordered by pin_number ascending starting at 1 */
    /* in-place eval: reads PIN_INPUT values, writes PIN_OUTPUT values.
       pin_values[i] corresponds to pin_number == i + 1. PIN_POWER entries are left untouched.
       Called whenever an input changed, and as often as sim.c likes in
       between, so the result may only depend on the levels. The outputs then
       change after the delays in ic_timing.c. state is this component
       instance's own memory (see IC_SEQ_STATE_BYTES in component.h) - almost
       every IC ignores it. NULL for an IC with a model of its own in sim.c:
       one that reacts to edges, keeps time or has datasheet requirements to
       check needs to know when its inputs changed, not just their levels.
       A PIN_BIDIR entry holds the level of its net and is overwritten with what
       the pin drives, SIG_HIZ while it is an input. */
    void (*eval)(SignalValue *pin_values, int pin_count, unsigned char *state);
    const IC_MemoryDef *memory; /* NULL unless this is a memory IC */
    const IC_Info *info;        /* NULL: no info card */
} IC_Def;

#define IC_REGISTRY_MAX 64

void ic_registry_register(const IC_Def *def);
const IC_Def *ic_registry_get(const char *name);

/* Standard DIP package footprint (grid cells) for a chip with this many pins -
   purely a function of pin_count, so every IC with the same pin count (e.g.
   two different DIP-14 parts) always renders with an identical body: fixed
   width, and a height driven by pins-per-side (pin_count / 2 pins on each
   side, split evenly, real-DIP-style - see component_init_ic). */
void ic_dip_body_size(int pin_count, int *out_w, int *out_h);

#endif
