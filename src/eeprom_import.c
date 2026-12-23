#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "eeprom_import.h"

/* Reads the rest of the file into data. Returns the byte count, or -1 with
   error filled in. */
static int parse_lines(FILE *f, unsigned char *data, int size, char *error, size_t error_cap) {
    char line[128];
    int count = 0;
    for (int line_number = 1; fgets(line, sizeof(line), f) != NULL; line_number++) {
        const char *text = line;
        if (line_number == 1 && strncmp(text, "\xEF\xBB\xBF", 3) == 0) text += 3; /* UTF-8 BOM, e.g. from Notepad */
        text += strspn(text, " \t\r\n");
        /* a line too long for the buffer arrives in pieces, but its first
           piece already fails the check below unless it's all whitespace */
        if (*text == '\0') continue;

        size_t digits = strspn(text, "01");
        if (digits != 8 || text[digits + strspn(text + digits, " \t\r\n")] != '\0') {
            snprintf(error, error_cap,
                     "Line %d is not a data byte. Each line must be exactly 8 binary digits, e.g. 11011001. "
                     "Nothing was imported.", line_number);
            return -1;
        }
        if (count >= size) {
            snprintf(error, error_cap, "The file has more than %d data lines, which is all this EEPROM can hold. "
                     "Nothing was imported.", size);
            return -1;
        }
        data[count++] = (unsigned char)strtol(text, NULL, 2);
    }
    if (ferror(f)) {
        snprintf(error, error_cap, "Could not read that file.");
        return -1;
    }
    if (count == 0) snprintf(error, error_cap, "That file contains no data.");
    return count > 0 ? count : -1;
}

int eeprom_import_file(const char *path, unsigned char *mem, int size, char *error, size_t error_cap) {
    FILE *f = fopen(path, "r");
    unsigned char *data = malloc((size_t)size);
    int count = -1;
    if (f == NULL || data == NULL) {
        snprintf(error, error_cap, "Could not open that file.");
    } else {
        count = parse_lines(f, data, size, error, error_cap);
        if (count > 0) memcpy(mem, data, (size_t)count);
    }
    free(data);
    if (f != NULL) fclose(f);
    return count;
}
