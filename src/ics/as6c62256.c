#include "as6c62256.h"
#include "../ic_registry.h"

/* AS6C62256-55PCN pinout (Alliance 32K x 8 Static RAM), matching the physical
   28-pin DIP: pins 1-14 down the left side, 15-28 back up the right (see
   component_init_ic). This is the pinout all 62256 RAMs share. It matches
   AT28C64B-15PU except for A14 and A13 where that has its NC pins. The I/O pins
   are inputs during a write; like those of the EEPROM they are listed as
   outputs, because sim.c only reads them when a write ends. Array order must
   stay ascending by pin_number: tmp[i] == pin_number i+1. */
static const IC_PinDef k_as6c62256_pins[28] = {
    { .pin_number = 1, .name = "A14", .direction = PIN_INPUT },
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
    { .pin_number = 26, .name = "A13", .direction = PIN_INPUT },
    { .pin_number = 27, .name = "WE", .direction = PIN_INPUT },  /* write enable, active low */
    { .pin_number = 28, .name = "VCC", .direction = PIN_POWER },
};

/* Reading and writing is modeled in sim.c, see eval_memory there. */
static const IC_MemoryDef k_as6c62256_memory = {
    .size = 32768,
    .address_bits = 15,
    .address_pins = { 10, 9, 8, 7, 6, 5, 4, 3, 25, 24, 21, 23, 2, 26, 1 },
    .is_ram = 1,
};

static const IC_Info k_as6c62256_info = {
    .kind = "Static RAM, 32K x 8",
    .features = {
        "55 ns access time",
        "Common data pins for reading and writing",
        "CE, OE and WE are active low",
        "High level only guaranteed to 2.4 V",
    },
    .usage = "Working memory of a CPU. Needs an SN74HCT245N between its data pins and an HC bus. "
             "Forgets everything without power.",
    .product_url = "https://www.digikey.at/de/products/detail/alliance-memory-inc/AS6C62256-55PCN/4234592",
};

static const IC_Def k_as6c62256_def = {
    .name = "AS6C62256-55PCN",
    .pin_count = 28,
    .pins = k_as6c62256_pins,
    .memory = &k_as6c62256_memory,
    .info = &k_as6c62256_info,
};

void ic_as6c62256_register(void) {
    ic_registry_register(&k_as6c62256_def);
}
