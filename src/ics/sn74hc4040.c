#include "sn74hc4040.h"
#include "../ic_registry.h"

/* Real TI SN74HC4040N pinout (12-Bit Asynchronous Binary Counter), matching
   the physical 16-pin DIP: pins 1-8 down the left side, 9-16 back up the
   right (see component_init_ic). TI labels the 12 outputs QA (LSB) through
   QL (MSB) rather than numbering them, to avoid confusing "output 1" with
   "pin 1" - QA is pin 9, QL is pin 1; the physical order is NOT simply
   ascending/descending by significance (a real die-layout quirk, verified
   against the primary TI datasheet SCLS160D and cross-checked independently -
   pins 1-7 go Q12,Q6,Q5,Q7,Q4,Q3,Q2 in that exact non-monotonic order).
   Array order must stay ascending by pin_number: tmp[i] == pin_number i+1.
   The counter itself is modeled in sim.c, see eval_counter there. */
static const IC_PinDef k_sn74hc4040_pins[16] = {
    { .pin_number = 1, .name = "Q12", .direction = PIN_OUTPUT },
    { .pin_number = 2, .name = "Q6", .direction = PIN_OUTPUT },
    { .pin_number = 3, .name = "Q5", .direction = PIN_OUTPUT },
    { .pin_number = 4, .name = "Q7", .direction = PIN_OUTPUT },
    { .pin_number = 5, .name = "Q4", .direction = PIN_OUTPUT },
    { .pin_number = 6, .name = "Q3", .direction = PIN_OUTPUT },
    { .pin_number = 7, .name = "Q2", .direction = PIN_OUTPUT },
    { .pin_number = 8, .name = "GND", .direction = PIN_POWER },
    { .pin_number = 9, .name = "Q1", .direction = PIN_OUTPUT },
    { .pin_number = 10, .name = "CLK", .direction = PIN_INPUT, .is_clock = 1 },  /* counts on the HIGH-to-LOW (falling) transition */
    { .pin_number = 11, .name = "CLR", .direction = PIN_INPUT },  /* asynchronous clear, active high */
    { .pin_number = 12, .name = "Q9", .direction = PIN_OUTPUT },
    { .pin_number = 13, .name = "Q8", .direction = PIN_OUTPUT },
    { .pin_number = 14, .name = "Q10", .direction = PIN_OUTPUT },
    { .pin_number = 15, .name = "Q11", .direction = PIN_OUTPUT },
    { .pin_number = 16, .name = "VCC", .direction = PIN_POWER },
};

static const IC_Info k_sn74hc4040_info = {
    .kind = "12-bit binary ripple counter",
    .features = {
        "Counts on the falling clock edge",
        "CLR is active high and asynchronous",
        "Outputs change one after another",
        "2 V to 6 V supply, 4 mA outputs",
    },
    .usage = "Divides a clock or steps through an EEPROM. Can not load a value, so it is no program "
             "counter for jumps.",
    .product_url = "https://www.digikey.at/de/products/detail/texas-instruments/SN74HC4040N/376736",
};

static const IC_Def k_sn74hc4040_def = {
    .name = "SN74HC4040N",
    .pin_count = 16,
    .pins = k_sn74hc4040_pins,
    .info = &k_sn74hc4040_info,
};

void ic_sn74hc4040_register(void) {
    ic_registry_register(&k_sn74hc4040_def);
}
