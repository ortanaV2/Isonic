#include "at28c64b.h"
#include "../ic_registry.h"

/* AT28C64B-15PU pinout (8K x 8 Parallel EEPROM), matching the physical
   28-pin DIP: pins 1-14 down the left side, 15-28 back up the right (see
   component_init_ic). This is the standard JEDEC byte-wide EEPROM pinout
   shared across the whole 2764/2864/28C64/28C256 family (VPP -> NC and
   PGM -> WE# versus the EPROM-only 2764) - reproduced here from that common,
   widely-documented layout rather than a freshly pulled datasheet PDF, so
   double check it against the actual Microchip/Atmel AT28C64B datasheet
   before wiring real hardware to it. Array order must stay ascending by
   pin_number: tmp[i] == pin_number i+1. */
static const IC_PinDef k_at28c64b_pins[28] = {
    { .pin_number = 1, .name = "NC", .direction = PIN_INPUT, .decorative = 1 },  /* not connected on the real die */
    { .pin_number = 2, .name = "A12", .direction = PIN_INPUT },
    { .pin_number = 3, .name = "A7", .direction = PIN_INPUT },
    { .pin_number = 4, .name = "A6", .direction = PIN_INPUT },
    { .pin_number = 5, .name = "A5", .direction = PIN_INPUT },
    { .pin_number = 6, .name = "A4", .direction = PIN_INPUT },
    { .pin_number = 7, .name = "A3", .direction = PIN_INPUT },
    { .pin_number = 8, .name = "A2", .direction = PIN_INPUT },
    { .pin_number = 9, .name = "A1", .direction = PIN_INPUT },
    { .pin_number = 10, .name = "A0", .direction = PIN_INPUT },
    { .pin_number = 11, .name = "IO0", .direction = PIN_OUTPUT },
    { .pin_number = 12, .name = "IO1", .direction = PIN_OUTPUT },
    { .pin_number = 13, .name = "IO2", .direction = PIN_OUTPUT },
    { .pin_number = 14, .name = "GND", .direction = PIN_POWER },
    { .pin_number = 15, .name = "IO3", .direction = PIN_OUTPUT },
    { .pin_number = 16, .name = "IO4", .direction = PIN_OUTPUT },
    { .pin_number = 17, .name = "IO5", .direction = PIN_OUTPUT },
    { .pin_number = 18, .name = "IO6", .direction = PIN_OUTPUT },
    { .pin_number = 19, .name = "IO7", .direction = PIN_OUTPUT },
    { .pin_number = 20, .name = "CE", .direction = PIN_INPUT },  /* chip enable, active low */
    { .pin_number = 21, .name = "A10", .direction = PIN_INPUT },
    { .pin_number = 22, .name = "OE", .direction = PIN_INPUT },  /* output enable, active low */
    { .pin_number = 23, .name = "A11", .direction = PIN_INPUT },
    { .pin_number = 24, .name = "A9", .direction = PIN_INPUT },
    { .pin_number = 25, .name = "A8", .direction = PIN_INPUT },
    { .pin_number = 26, .name = "NC", .direction = PIN_INPUT, .decorative = 1 },  /* not connected on the real die */
    { .pin_number = 27, .name = "WE", .direction = PIN_INPUT },  /* write enable, active low */
    { .pin_number = 28, .name = "VCC", .direction = PIN_POWER },
};

/* Reading and writing is modeled in sim.c, see eval_memory there. */
static const IC_MemoryDef k_at28c64b_memory = {
    .size = 8192,
    .address_bits = 13,
    .address_pins = { 10, 9, 8, 7, 6, 5, 4, 3, 25, 24, 21, 23, 2 },
};

static const IC_Info k_at28c64b_info = {
    .kind = "EEPROM, 8K x 8",
    .features = {
        "150 ns access time, up to 10 ms per write",
        "Keeps its data without power",
        "CE, OE and WE are active low",
        "High level only guaranteed to 2.4 V",
    },
    .usage = "Program or microcode memory, or a lookup table. Too slow at writing for working memory. "
             "Needs an SN74HCT245N between its data pins and an HC bus.",
    .product_url = "https://www.digikey.at/de/products/detail/microchip-technology/AT28C64B-15PU/1008529",
};

static const IC_Def k_at28c64b_def = {
    .name = "AT28C64B-15PU",
    .pin_count = 28,
    .pins = k_at28c64b_pins,
    .memory = &k_at28c64b_memory,
    .info = &k_at28c64b_info,
};

void ic_at28c64b_register(void) {
    ic_registry_register(&k_at28c64b_def);
}
