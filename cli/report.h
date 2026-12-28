#ifndef ISONIC_CLI_REPORT_H
#define ISONIC_CLI_REPORT_H

/* Every finding is printed as one line, "error: ...", "warning: ..." or
   "note: ...". Errors decide the exit code. */
typedef enum { REPORT_NOTE, REPORT_WARNING, REPORT_ERROR } ReportLevel;

void report(ReportLevel level, const char *format, ...)
#ifdef __GNUC__
    __attribute__((format(printf, 2, 3)))
#endif
    ;
int report_count(ReportLevel level);

#endif
