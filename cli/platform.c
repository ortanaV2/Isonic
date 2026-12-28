#include <stdio.h>
#include "../src/platform_win32.h"
#ifdef _WIN32
#include <windows.h>
#endif

/* The two functions schematic_io.c needs, without the rest of platform_win32.c. */

int platform_flush_to_disk(FILE *f) {
    return fflush(f) == 0;
}

int platform_replace_file(const char *from, const char *to) {
#ifdef _WIN32
    return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return rename(from, to) == 0;
#endif
}
