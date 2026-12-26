#ifndef ISONIC_IC_MEMORY_H
#define ISONIC_IC_MEMORY_H

#include "component.h"

/* The contents of memory ICs, i.e. every IC_Def with a `memory` entry. They
   live in a pool of their own, outside Component and Circuit (see
   ic_memory.c). */

/* Bytes c holds, 0 if it isn't a memory IC (or NULL). */
int ic_memory_size(const Component *c);

/* c's own ic_memory_size(c) bytes (claims a slot on first use). NULL if c isn't
   a memory IC or memory ran out. For the simulation and for the "Manage Data"
   editor UI (data_editor.h), which reads/writes content directly, bypassing
   the pins. */
unsigned char *ic_memory(Component *c);

/* Frees c's slot. Only for components no undo snapshot can refer to, e.g. a
   scratch Circuit's - a chip deleted from the open document keeps its slot so
   undo can restore it. No-op if c isn't a memory IC. */
void ic_memory_release(Component *c);

/* Frees every slot not used by one of these components - for when a new
   document has replaced the old one and its undo history is gone too. */
void ic_memory_release_unused(const Component *components, int count);

/* The address currently on the address pins (anything but a high level counts
   as 0), read from the cached Pin.value - purely for the "Manage Data" editor
   to highlight the addressed row, independent of CE/OE/WE. -1 if c isn't a
   memory IC. */
int ic_memory_current_address(const Component *c);

#endif
