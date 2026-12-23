#ifndef ISONIC_EEPROM_IMPORT_H
#define ISONIC_EEPROM_IMPORT_H

#include <stddef.h>

/* Loads a plain-text data file (.txt) into mem: one byte per line, as
   exactly 8 binary digits, MSB first - the first line goes to address 0, the
   next to address 1, and so on. Blank lines are skipped and don't take up an
   address. Bytes past the end of the file keep their current value.

   Returns the number of bytes loaded, or -1 with a message for the user in
   error if the file can't be read, isn't in this format, or holds more than
   size bytes - in which case mem is left completely untouched. */
int eeprom_import_file(const char *path, unsigned char *mem, int size, char *error, size_t error_cap);

#endif
