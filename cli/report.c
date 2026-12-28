#include <stdarg.h>
#include <stdio.h>
#include "report.h"

static int g_counts[3];

void report(ReportLevel level, const char *format, ...) {
    static const char *names[] = { "note", "warning", "error" };
    va_list args;
    va_start(args, format);
    printf("%s: ", names[level]);
    vprintf(format, args);
    printf("\n");
    va_end(args);
    g_counts[level]++;
}

int report_count(ReportLevel level) {
    return g_counts[level];
}
