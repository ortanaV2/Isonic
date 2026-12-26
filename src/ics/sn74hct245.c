#include "sn74hct245.h"
#include "../ic_registry.h"

/* Real TI SN74HCT245N pinout (Octal Bus Transceiver, 3-State), matching the
   physical 20-pin DIP: pins 1-10 down the left side, 11-20 back up the right
   (see component_init_ic). B1 sits opposite A1, so the B pins count downwards.
   The inputs are TTL-compatible, which Isonic can't show: it only knows logic
   levels, not voltages. Array order must stay ascending by pin_number:
   tmp[i] == pin_number i+1. */
static const IC_PinDef k_sn74hct245_pins[20] = {
    { .pin_number = 1, .name = "DIR", .direction = PIN_INPUT },  /* high: A to B, low: B to A */
    { .pin_number = 2, .name = "A1", .direction = PIN_BIDIR },
    { .pin_number = 3, .name = "A2", .direction = PIN_BIDIR },
    { .pin_number = 4, .name = "A3", .direction = PIN_BIDIR },
    { .pin_number = 5, .name = "A4", .direction = PIN_BIDIR },
    { .pin_number = 6, .name = "A5", .direction = PIN_BIDIR },
    { .pin_number = 7, .name = "A6", .direction = PIN_BIDIR },
    { .pin_number = 8, .name = "A7", .direction = PIN_BIDIR },
    { .pin_number = 9, .name = "A8", .direction = PIN_BIDIR },
    { .pin_number = 10, .name = "GND", .direction = PIN_POWER },
    { .pin_number = 11, .name = "B8", .direction = PIN_BIDIR },
    { .pin_number = 12, .name = "B7", .direction = PIN_BIDIR },
    { .pin_number = 13, .name = "B6", .direction = PIN_BIDIR },
    { .pin_number = 14, .name = "B5", .direction = PIN_BIDIR },
    { .pin_number = 15, .name = "B4", .direction = PIN_BIDIR },
    { .pin_number = 16, .name = "B3", .direction = PIN_BIDIR },
    { .pin_number = 17, .name = "B2", .direction = PIN_BIDIR },
    { .pin_number = 18, .name = "B1", .direction = PIN_BIDIR },
    { .pin_number = 19, .name = "OE", .direction = PIN_INPUT },  /* output enable, active low */
    { .pin_number = 20, .name = "VCC", .direction = PIN_POWER },
};

/* Without a valid OE nothing is driven, like SN74HC244N. Without a valid DIR
   either side may be the one that drives. */
static void sn74hct245_eval(SignalValue *v, int pin_count, unsigned char *state) {
    (void)pin_count; /* always 20 for this IC */
    (void)state;
    SignalValue dir = v[0], oe = v[18];
    for (int i = 0; i < 8; i++) {
        SignalValue *a = &v[1 + i], *b = &v[17 - i];
        SignalValue from_a = *a, from_b = *b;
        if (oe != SIG_LOW) {
            *a = *b = SIG_HIZ;
        } else if (dir == SIG_HIGH) {
            *a = SIG_HIZ;
            *b = from_a;
        } else if (dir == SIG_LOW) {
            *a = from_b;
            *b = SIG_HIZ;
        } else {
            *a = *b = SIG_UNKNOWN;
        }
    }
}

static const IC_Info k_sn74hct245_info = {
    .kind = "Octal bus transceiver with tri-state outputs",
    .features = {
        "DIR high: A to B, low: B to A",
        "OE is active low and isolates both sides",
        "2 V already counts as high",
        "4.5 V to 5.5 V supply, 6 mA outputs",
    },
    .usage = "Connects an EEPROM or RAM to the bus: it accepts their 2.4 V high level and drives the "
             "bus with full CMOS levels.",
    .product_url = "https://www.digikey.at/de/products/detail/texas-instruments/SN74HCT245N/277258",
};

static const IC_Def k_sn74hct245_def = {
    .name = "SN74HCT245N",
    .pin_count = 20,
    .pins = k_sn74hct245_pins,
    .eval = sn74hct245_eval,
    .info = &k_sn74hct245_info,
};

void ic_sn74hct245_register(void) {
    ic_registry_register(&k_sn74hct245_def);
}
