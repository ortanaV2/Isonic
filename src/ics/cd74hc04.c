#include "cd74hc04.h"
#include "../ic_registry.h"

/* Real CD74HC04E pinout (TI Hex Inverter) - same 74HC04 function and pinout
   as the more commonly cited SN74HC04N, just TI's alternate "CD"-prefixed
   catalog branding (picked because it's the one actually in stock as a
   through-hole DIP right now). Matches the physical 14-pin DIP: pins 1-7
   down the left side, 8-14 back up the right (see component_init_ic) - also
   drives eval() indexing below (array order must stay ascending by
   pin_number: tmp[i] == pin_number i+1). */
static const IC_PinDef k_cd74hc04_pins[14] = {
    { .pin_number = 1, .name = "1A", .direction = PIN_INPUT },
    { .pin_number = 2, .name = "1Y", .direction = PIN_OUTPUT },
    { .pin_number = 3, .name = "2A", .direction = PIN_INPUT },
    { .pin_number = 4, .name = "2Y", .direction = PIN_OUTPUT },
    { .pin_number = 5, .name = "3A", .direction = PIN_INPUT },
    { .pin_number = 6, .name = "3Y", .direction = PIN_OUTPUT },
    { .pin_number = 7, .name = "GND", .direction = PIN_POWER },
    { .pin_number = 8, .name = "4Y", .direction = PIN_OUTPUT },
    { .pin_number = 9, .name = "4A", .direction = PIN_INPUT },
    { .pin_number = 10, .name = "5Y", .direction = PIN_OUTPUT },
    { .pin_number = 11, .name = "5A", .direction = PIN_INPUT },
    { .pin_number = 12, .name = "6Y", .direction = PIN_OUTPUT },
    { .pin_number = 13, .name = "6A", .direction = PIN_INPUT },
    { .pin_number = 14, .name = "VCC", .direction = PIN_POWER },
};

static SignalValue not1(SignalValue a) {
    if (a == SIG_CONFLICT) return SIG_CONFLICT;
    if (a == SIG_UNKNOWN) return SIG_UNKNOWN;
    return (a == SIG_HIGH) ? SIG_LOW : SIG_HIGH;
}

static void cd74hc04_eval(SignalValue *v, int pin_count, unsigned char *state) {
    (void)pin_count; /* always 14 for this IC */
    (void)state;
    v[1]  = not1(v[0]);  /* 1Y = NOT 1A */
    v[3]  = not1(v[2]);  /* 2Y = NOT 2A */
    v[5]  = not1(v[4]);  /* 3Y = NOT 3A */
    v[7]  = not1(v[8]);  /* 4Y = NOT 4A */
    v[9]  = not1(v[10]); /* 5Y = NOT 5A */
    v[11] = not1(v[12]); /* 6Y = NOT 6A */
}

static const IC_Info k_cd74hc04_info = {
    .kind = "Hex inverter",
    .features = {
        "Six independent inverters",
        "Delay 21 ns maximum",
        "CMOS inputs, need about 3.5 V for high",
        "2 V to 6 V supply, 4 mA outputs",
    },
    .usage = "Inverts control signals. The replacement has the same pinout and also understands the "
             "2.4 V high level of an EEPROM or RAM.",
    .replaced_by = "SN74HCT04N",
    .product_url = "https://www.digikey.at/de/products/detail/texas-instruments/CD74HC04E/475888",
};

static const IC_Def k_cd74hc04_def = {
    .name = "CD74HC04E",
    .pin_count = 14,
    .pins = k_cd74hc04_pins,
    .eval = cd74hc04_eval,
    .info = &k_cd74hc04_info,
};

static const IC_Info k_sn74hct04_info = {
    .kind = "Hex inverter with TTL inputs",
    .features = {
        "Six independent inverters",
        "Delay 14 ns typical, 25 ns maximum",
        "2 V already counts as high",
        "4.5 V to 5.5 V supply, 4 mA outputs",
    },
    .usage = "Turns active-high control signals into the active-low ones that OE, CE or WE need. Can "
             "be connected directly to an EEPROM or RAM.",
    .product_url = "https://www.digikey.at/de/products/detail/texas-instruments/SN74HCT04N/277251",
};

/* Same pinout and function, but with TTL-compatible inputs, and other timing
   (see ic_timing.c). Isonic only knows logic levels, not voltages. */
static const IC_Def k_sn74hct04_def = {
    .name = "SN74HCT04N",
    .pin_count = 14,
    .pins = k_cd74hc04_pins,
    .eval = cd74hc04_eval,
    .info = &k_sn74hct04_info,
};

void ic_cd74hc04_register(void) {
    ic_registry_register(&k_cd74hc04_def);
    ic_registry_register(&k_sn74hct04_def);
}
