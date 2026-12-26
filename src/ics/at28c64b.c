#include <stdlib.h>
#include <string.h>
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

/* Absolute pin index (0-based, pin_number - 1) of A0..A12, read off the pin
   table above. Reading and writing is modeled in sim.c, see eval_eeprom there. */
static const int k_addr_idx[13] = { 9, 8, 7, 6, 5, 4, 3, 2, 24, 23, 20, 22, 1 };

/* Per-instance memory, kept OUTSIDE Component/Circuit entirely: 8KB embedded
   in every Component would balloon Circuit (and each of undo.c's snapshots of
   it). Each AT28C64B instead owns one heap-allocated slot, claimed when it's
   placed (see circuit_add_ic) and identified by its own seq_state (see
   IC_SEQ_STATE_BYTES in component.h):
     bytes 0-1  slot index + 1, little endian (0 = no slot claimed yet, which
                is what component_init_ic's memset already gives us for free)
     bytes 2-3  unused

   The table grows on demand, so two chips never share a slot. A deleted
   chip's slot is deliberately NOT freed right away - undo snapshots carry the
   slot index too, and undoing the delete must bring the contents back. Slots
   are only freed once nothing can refer to them anymore, see
   ic_at28c64b_release and ic_at28c64b_release_unused. */
#define AT28C64B_MAX_SLOTS 0xFFFE /* largest count whose index + 1 fits bytes 0-1 */
static unsigned char **g_slots; /* NULL entries are free */
static int g_slot_count;

/* This instance's slot index, or -1 if it has none. */
static int at28c64b_slot_index(const unsigned char *state) {
    int slot = (state[0] | (state[1] << 8)) - 1;
    return (slot < g_slot_count && slot >= 0 && g_slots[slot] != NULL) ? slot : -1;
}

/* This instance's memory, claiming a factory-erased slot first if it has none.
   NULL only if out of memory - never another chip's slot. */
static unsigned char *at28c64b_mem_for(unsigned char *state) {
    int slot = at28c64b_slot_index(state);
    if (slot >= 0) return g_slots[slot];

    for (slot = 0; slot < g_slot_count && g_slots[slot] != NULL; slot++) {}
    if (slot == g_slot_count) {
        if (g_slot_count >= AT28C64B_MAX_SLOTS) return NULL;
        int new_count = g_slot_count > 0 ? g_slot_count * 2 : 16;
        if (new_count > AT28C64B_MAX_SLOTS) new_count = AT28C64B_MAX_SLOTS;
        unsigned char **grown = realloc(g_slots, (size_t)new_count * sizeof(*grown));
        if (grown == NULL) return NULL;
        for (int i = g_slot_count; i < new_count; i++) grown[i] = NULL;
        g_slots = grown;
        g_slot_count = new_count;
    }

    unsigned char *mem = malloc(AT28C64B_SIZE);
    if (mem == NULL) return NULL;
    memset(mem, 0xFF, AT28C64B_SIZE); /* factory-erased, same as the real chip */
    g_slots[slot] = mem;
    state[0] = (unsigned char)((slot + 1) & 0xFF);
    state[1] = (unsigned char)((slot + 1) >> 8);
    return mem;
}

static const IC_Def k_at28c64b_def = {
    .name = "AT28C64B-15PU",
    .pin_count = 28,
    .pins = k_at28c64b_pins,
};

void ic_at28c64b_register(void) {
    ic_registry_register(&k_at28c64b_def);
}

int ic_at28c64b_is(const Component *c) {
    return c->ic_def == &k_at28c64b_def;
}

unsigned char *ic_at28c64b_memory(Component *c) {
    if (!ic_at28c64b_is(c)) return NULL;
    return at28c64b_mem_for(c->seq_state);
}

void ic_at28c64b_release(Component *c) {
    if (!ic_at28c64b_is(c)) return;
    int slot = at28c64b_slot_index(c->seq_state);
    if (slot >= 0) {
        free(g_slots[slot]);
        g_slots[slot] = NULL;
    }
    c->seq_state[0] = 0;
    c->seq_state[1] = 0;
}

void ic_at28c64b_release_unused(const Component *components, int count) {
    for (int slot = 0; slot < g_slot_count; slot++) {
        if (g_slots[slot] == NULL) continue;
        int used = 0;
        for (int i = 0; i < count && !used; i++) {
            const Component *c = &components[i];
            used = c->in_use && ic_at28c64b_is(c) && at28c64b_slot_index(c->seq_state) == slot;
        }
        if (!used) {
            free(g_slots[slot]);
            g_slots[slot] = NULL;
        }
    }
}

int ic_at28c64b_current_address(const Component *c) {
    if (!ic_at28c64b_is(c)) return -1;
    int addr = 0;
    for (int i = 0; i < 13; i++) {
        if (c->pins[k_addr_idx[i]].value == SIG_HIGH) addr |= (1 << i);
    }
    return addr;
}
