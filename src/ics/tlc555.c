#include "tlc555.h"
#include "../ic_registry.h"

/* Real TI TLC555 pinout (CMOS Timer), matching the physical 8-pin DIP: pins
   1-4 down the left side, 5-8 back up the right (see component_init_ic) -
   pin-compatible with the classic bipolar NE555. Array order must stay
   ascending by pin_number: tmp[i] == pin_number i+1.

   The real 555 is fundamentally an ANALOG part: TRIG/THRES are compared
   against 1/3 and 2/3 of VCC by two internal comparators driving an SR
   latch, and in the classic astable/monostable circuits those two pins are
   tied to an external RC network whose charge/discharge time sets the
   period - Isonic has no resistor/capacitor components and no continuous-
   voltage concept on a wire, so that timing can't be computed from real
   component values here.

   What IS modeled faithfully is the chip's internal architecture: a set/
   reset latch driven by TRIG (set) and THRES (reset), an active-low RESET
   pin that overrides both, and an open-collector DISCH output that's off
   (SIG_HIZ) while the latch is set and pulled low while it's reset - exactly
   the real comparator/latch/discharge-transistor topology. TRIG and THRES
   are ordinary digital inputs here: driving TRIG low (a real external
   trigger) starts a period; driving THRES high (a real external threshold
   trip) ends one early; RESET low aborts unconditionally - all real,
   functional behavior. The one simplification: a pin that is NOT driven from
   outside (the normal wiring, where it would be tied to the RC node this
   simulator can't represent) acts after a fixed time instead of a real
   RC-derived one - see eval_timer in sim.c, where all of this is modeled. CONT
   (the analog control-voltage pin) is there only for pinout fidelity - it has
   no digital equivalent to wire up. */
static const IC_PinDef k_tlc555_pins[8] = {
    { .pin_number = 1, .name = "GND", .direction = PIN_POWER },
    { .pin_number = 2, .name = "TRIG", .direction = PIN_INPUT },  /* driving low sets the latch (starts a period) */
    { .pin_number = 3, .name = "OUT", .direction = PIN_OUTPUT },
    { .pin_number = 4, .name = "RESET", .direction = PIN_INPUT },  /* active low, overrides everything */
    { .pin_number = 5, .name = "CONT", .direction = PIN_INPUT, .decorative = 1 },  /* analog control voltage - not wired, see note above; decorative so it's not flagged as a floating pin */
    { .pin_number = 6, .name = "THRES", .direction = PIN_INPUT },  /* driving high resets the latch (ends a period) */
    { .pin_number = 7, .name = "DISCH", .direction = PIN_OUTPUT }, /* open-collector: SIG_HIZ while set, LOW while reset */
    { .pin_number = 8, .name = "VCC", .direction = PIN_POWER },
};

static const IC_Info k_tlc555_info = {
    .kind = "CMOS timer",
    .features = {
        "Pin-compatible with the NE555",
        "Up to 2.1 MHz",
        "2 V to 15 V supply",
        "Sinks far more current than it sources",
    },
    .usage = "Slow clock or a single pulse, set by resistors and a capacitor. The replacement has the "
             "same pinout and function.",
    .replaced_by = "LMC555CN",
    .product_url = "https://www.digikey.at/de/products/detail/texas-instruments/TLC555CP/277502",
};

static const IC_Def k_tlc555_def = {
    .name = "TLC555",
    .pin_count = 8,
    .pins = k_tlc555_pins,
    .info = &k_tlc555_info,
};

static const IC_Info k_lmc555_info = {
    .kind = "CMOS timer",
    .features = {
        "Pin-compatible with the NE555",
        "Up to 3 MHz",
        "CMOS-compatible output at 5 V",
        "RESET is active low",
    },
    .usage = "Slow clock for testing, set by two resistors and a capacitor. Isonic has neither, so "
             "here it takes half a second per phase.",
    .product_url = "https://www.digikey.at/de/products/detail/texas-instruments/LMC555CN-NOPB/32623",
};

/* Same pinout and function, only the timing differs (see ic_timing.c). */
static const IC_Def k_lmc555_def = {
    .name = "LMC555CN",
    .pin_count = 8,
    .pins = k_tlc555_pins,
    .info = &k_lmc555_info,
};

void ic_tlc555_register(void) {
    ic_registry_register(&k_tlc555_def);
    ic_registry_register(&k_lmc555_def);
}
