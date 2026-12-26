#include "sn74hc163.h"
#include "../ic_registry.h"

/* Real TI SN74HC163N pinout (Synchronous 4-Bit Binary Counter), matching the
   physical 16-pin DIP: pins 1-8 down the left side, 9-16 back up the right (see
   component_init_ic). A/QA is the lowest bit, D/QD the highest. Everything
   happens on the rising edge of CLK, even clearing; CLR comes before LOAD, and
   LOAD before counting, which needs ENP and ENT. RCO is high at 15 while ENT is,
   without waiting for CLK. To cascade, connect it to ENT of the next counter.
   Array order must stay ascending by pin_number: tmp[i] == pin_number i+1.
   The counter itself is modeled in sim.c, see eval_sync_counter there. */
static const IC_PinDef k_sn74hc163_pins[16] = {
    { .pin_number = 1, .name = "CLR", .direction = PIN_INPUT },  /* synchronous clear, active low */
    { .pin_number = 2, .name = "CLK", .direction = PIN_INPUT, .is_clock = 1 },
    { .pin_number = 3, .name = "A", .direction = PIN_INPUT },
    { .pin_number = 4, .name = "B", .direction = PIN_INPUT },
    { .pin_number = 5, .name = "C", .direction = PIN_INPUT },
    { .pin_number = 6, .name = "D", .direction = PIN_INPUT },
    { .pin_number = 7, .name = "ENP", .direction = PIN_INPUT },
    { .pin_number = 8, .name = "GND", .direction = PIN_POWER },
    { .pin_number = 9, .name = "LOAD", .direction = PIN_INPUT },  /* synchronous load, active low */
    { .pin_number = 10, .name = "ENT", .direction = PIN_INPUT },
    { .pin_number = 11, .name = "QD", .direction = PIN_OUTPUT },
    { .pin_number = 12, .name = "QC", .direction = PIN_OUTPUT },
    { .pin_number = 13, .name = "QB", .direction = PIN_OUTPUT },
    { .pin_number = 14, .name = "QA", .direction = PIN_OUTPUT },
    { .pin_number = 15, .name = "RCO", .direction = PIN_OUTPUT, .not_a_clock = 1 },
    { .pin_number = 16, .name = "VCC", .direction = PIN_POWER },
};

static const IC_Info k_sn74hc163_info = {
    .kind = "4-bit synchronous counter, loadable",
    .features = {
        "Counts on the rising clock edge",
        "LOAD and CLR are active low and synchronous",
        "Counts while ENP and ENT are high",
        "RCO and ENT cascade several counters",
    },
    .usage = "Program counter with jumps. Two make 8 bits: same clock for both, RCO of the lower one "
             "to ENT of the upper one.",
    .product_url = "https://www.digikey.at/de/products/detail/texas-instruments/SN74HC163N/376948",
};

static const IC_Def k_sn74hc163_def = {
    .name = "SN74HC163N",
    .pin_count = 16,
    .pins = k_sn74hc163_pins,
    .info = &k_sn74hc163_info,
};

void ic_sn74hc163_register(void) {
    ic_registry_register(&k_sn74hc163_def);
}
