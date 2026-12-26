#include <stdlib.h>
#include <string.h>
#include "ic_memory.h"
#include "ic_registry.h"

/* Kept OUTSIDE Component/Circuit entirely: up to 32KB embedded in every
   Component would balloon Circuit (and each of undo.c's snapshots of it). Each
   memory IC instead owns one heap-allocated slot, claimed when it's placed (see
   circuit_add_ic) and identified by its own seq_state (see IC_SEQ_STATE_BYTES
   in component.h):
     bytes 0-1  slot index + 1, little endian (0 = no slot claimed yet, which
                is what component_init_ic's memset already gives us for free)
     bytes 2-3  unused

   The table grows on demand, so two chips never share a slot. A deleted
   chip's slot is deliberately NOT freed right away - undo snapshots carry the
   slot index too, and undoing the delete must bring the contents back. Slots
   are only freed once nothing can refer to them anymore, see
   ic_memory_release and ic_memory_release_unused. */
typedef struct {
    unsigned char *bytes; /* NULL if the slot is free */
    int size;
} Slot;

#define MAX_SLOTS 0xFFFE /* largest count whose index + 1 fits bytes 0-1 */
static Slot *g_slots;
static int g_slot_count;

int ic_memory_size(const Component *c) {
    return c != NULL && c->ic_def != NULL && c->ic_def->memory != NULL ? c->ic_def->memory->size : 0;
}

/* This instance's slot index, or -1 if it has none. A slot of another size
   isn't its own: undo.c can hand a component the seq_state of a different IC
   that was in the same place of the component table. */
static int slot_index(const Component *c) {
    int slot = (c->seq_state[0] | (c->seq_state[1] << 8)) - 1;
    if (slot < 0 || slot >= g_slot_count || g_slots[slot].bytes == NULL) return -1;
    return g_slots[slot].size == ic_memory_size(c) ? slot : -1;
}

/* An EEPROM leaves the factory erased, a RAM powers up with random contents. */
static void fill_new(unsigned char *bytes, const Component *c) {
    int size = ic_memory_size(c);
    memset(bytes, 0xFF, (size_t)size);
    if (!c->ic_def->memory->is_ram) return;
    for (int i = 0; i < size; i++) bytes[i] = power_up_random_byte();
}

unsigned char *ic_memory(Component *c) {
    int size = ic_memory_size(c);
    if (size == 0) return NULL;
    int slot = slot_index(c);
    if (slot >= 0) return g_slots[slot].bytes;

    /* claims a new slot - NULL only if out of memory, never another chip's */
    for (slot = 0; slot < g_slot_count && g_slots[slot].bytes != NULL; slot++) {}
    if (slot == g_slot_count) {
        if (g_slot_count >= MAX_SLOTS) return NULL;
        int new_count = g_slot_count > 0 ? g_slot_count * 2 : 16;
        if (new_count > MAX_SLOTS) new_count = MAX_SLOTS;
        Slot *grown = realloc(g_slots, (size_t)new_count * sizeof(*grown));
        if (grown == NULL) return NULL;
        for (int i = g_slot_count; i < new_count; i++) grown[i] = (Slot){ NULL, 0 };
        g_slots = grown;
        g_slot_count = new_count;
    }

    unsigned char *bytes = malloc((size_t)size);
    if (bytes == NULL) return NULL;
    fill_new(bytes, c);
    g_slots[slot] = (Slot){ bytes, size };
    c->seq_state[0] = (unsigned char)((slot + 1) & 0xFF);
    c->seq_state[1] = (unsigned char)((slot + 1) >> 8);
    return bytes;
}

static void free_slot(int slot) {
    free(g_slots[slot].bytes);
    g_slots[slot] = (Slot){ NULL, 0 };
}

void ic_memory_release(Component *c) {
    if (ic_memory_size(c) == 0) return;
    int slot = slot_index(c);
    if (slot >= 0) free_slot(slot);
    c->seq_state[0] = 0;
    c->seq_state[1] = 0;
}

void ic_memory_release_unused(const Component *components, int count) {
    for (int slot = 0; slot < g_slot_count; slot++) {
        if (g_slots[slot].bytes == NULL) continue;
        int used = 0;
        for (int i = 0; i < count && !used; i++) {
            const Component *c = &components[i];
            used = c->in_use && ic_memory_size(c) > 0 && slot_index(c) == slot;
        }
        if (!used) free_slot(slot);
    }
}

int ic_memory_current_address(const Component *c) {
    if (ic_memory_size(c) == 0) return -1;
    const IC_MemoryDef *memory = c->ic_def->memory;
    int address = 0;
    for (int i = 0; i < memory->address_bits; i++) {
        if (c->pins[memory->address_pins[i] - 1].value == SIG_HIGH) address |= 1 << i;
    }
    return address;
}
