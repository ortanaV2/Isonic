#include "tc74hc373.h"
#include "../ic_registry.h"

/* Real TC74HC373APF pinout (Toshiba Octal Transparent D-Type Latch) - the
   74HC373 function is standardized across manufacturers (TI's SN74HC373N/
   CD74HC373E use the identical pinout), so Toshiba's second-sourced part is
   pin-for-pin the same; picked because it's the one actually in stock as a
   through-hole DIP right now (the TI-branded 373 variants are all
   backordered at the usual distributors). Matches the physical 20-pin DIP:
   pins 1-10 down the left side, 11-20 back up the right (see
   component_init_ic). D/Q pins interleave across the package rather than
   running in tidy blocks - a real datasheet quirk, not a mistake. Array
   order must stay ascending by pin_number: tmp[i] == pin_number i+1.

   OE (active low) tri-states all 8 Q outputs regardless of LE, matching the
   real chip: on real silicon OE only gates the output BUFFER stage, never
   the internal latch storage, so cycling OE never disturbs a held value.
   The latch itself is modeled in sim.c, see eval_latch there. */
static const IC_PinDef k_tc74hc373_pins[20] = {
    { .pin_number = 1, .name = "OE", .direction = PIN_INPUT },  /* output enable, active low - tri-states all 8 Q outputs when deasserted (see note above and buf_tristate-equivalent handling below). Deliberately NOT marked decorative: real hardware genuinely needs it tied to a defined level (usually GND) if you want it permanently enabled - leaving it floating in the schematic is exactly the mistake the floating-pin warning exists to catch. */
    { .pin_number = 2, .name = "1Q", .direction = PIN_OUTPUT },
    { .pin_number = 3, .name = "1D", .direction = PIN_INPUT },
    { .pin_number = 4, .name = "2D", .direction = PIN_INPUT },
    { .pin_number = 5, .name = "2Q", .direction = PIN_OUTPUT },
    { .pin_number = 6, .name = "3Q", .direction = PIN_OUTPUT },
    { .pin_number = 7, .name = "3D", .direction = PIN_INPUT },
    { .pin_number = 8, .name = "4D", .direction = PIN_INPUT },
    { .pin_number = 9, .name = "4Q", .direction = PIN_OUTPUT },
    { .pin_number = 10, .name = "GND", .direction = PIN_POWER },
    { .pin_number = 11, .name = "LE", .direction = PIN_INPUT },  /* latch enable, active high, shared by all 8 */
    { .pin_number = 12, .name = "5Q", .direction = PIN_OUTPUT },
    { .pin_number = 13, .name = "5D", .direction = PIN_INPUT },
    { .pin_number = 14, .name = "6D", .direction = PIN_INPUT },
    { .pin_number = 15, .name = "6Q", .direction = PIN_OUTPUT },
    { .pin_number = 16, .name = "7Q", .direction = PIN_OUTPUT },
    { .pin_number = 17, .name = "7D", .direction = PIN_INPUT },
    { .pin_number = 18, .name = "8D", .direction = PIN_INPUT },
    { .pin_number = 19, .name = "8Q", .direction = PIN_OUTPUT },
    { .pin_number = 20, .name = "VCC", .direction = PIN_POWER },
};

static const IC_Info k_tc74hc373_info = {
    .kind = "Octal D-latch with tri-state outputs",
    .features = {
        "Follows D while LE is high, holds while low",
        "OE is active low",
        "Delay 14 ns typical, 31 ns maximum",
        "2 V to 6 V supply, 6 mA outputs",
    },
    .usage = "Level-triggered 8-bit register that can sit directly on the bus. Do not feed its output "
             "back to its input while LE is high.",
    .product_url = "https://www.digikey.at/de/products/detail/toshiba-semiconductor-and-storage/TC74HC373APF/870501",
};

static const IC_Def k_tc74hc373_def = {
    .name = "TC74HC373APF",
    .pin_count = 20,
    .pins = k_tc74hc373_pins,
    .info = &k_tc74hc373_info,
};

void ic_tc74hc373_register(void) {
    ic_registry_register(&k_tc74hc373_def);
}
