#ifndef ISONIC_CLI_DESIGN_H
#define ISONIC_CLI_DESIGN_H

#include "../src/circuit.h"

/* A circuit described by its ICs and connections, without any coordinates. The
   file format is documented in README.md. */

#define DESIGN_MAX_ICS 128
#define DESIGN_MAX_SIGNALS 256
#define DESIGN_MAX_NETS 1024
#define DESIGN_MAX_NET_PINS 64
#define DESIGN_MAX_LINES 2048
#define DESIGN_NAME_LEN 48

/* In the order of the zones from top to bottom, see "Processor Wiring Layout". */
typedef enum {
    SIGNAL_GND,
    SIGNAL_POWER,
    SIGNAL_CONTROL,  /* Input terminals on the left */
    SIGNAL_STATUS,   /* Output terminals on the left, between the control wires */
    SIGNAL_INTERNAL, /* interconnect bus, no terminals */
    SIGNAL_BUS,      /* main bus: Output terminals on the left */
    SIGNAL_INPUT     /* input bus: Input terminals on the right */
} SignalKind;

typedef struct {
    char name[DESIGN_NAME_LEN];
    char label[DESIGN_NAME_LEN]; /* shown in the schematic */
    SignalKind kind;
    int width;
    int first_net; /* its bits are nets first_net .. first_net + width - 1 */
} Signal;

typedef struct {
    int ic, pin; /* index into Design.ics, 0-based pin index */
} PinRef;

typedef struct {
    int signal, bit;
    PinRef pins[DESIGN_MAX_NET_PINS];
    int pin_count;
    int is_unused; /* bit of an input bus that is meant to have no pins */
} DesignNet;

typedef struct {
    char name[DESIGN_NAME_LEN];
    const IC_Def *def;
    int net_of_pin[MAX_PINS_PER_COMPONENT]; /* -1 = not connected */
    unsigned char *data;                    /* initial EEPROM contents or NULL */
} DesignIC;

typedef struct {
    int number;
    char *text;
} DesignLine;

typedef struct {
    char title[DESIGN_NAME_LEN];
    DesignIC ics[DESIGN_MAX_ICS]; /* from left to right */
    int ic_count;
    Signal signals[DESIGN_MAX_SIGNALS]; /* 0 is GND, 1 is +5V */
    int signal_count;
    DesignNet nets[DESIGN_MAX_NETS];
    int net_count;
    DesignLine test_lines[DESIGN_MAX_LINES]; /* everything from the first "test" on, see testbench.c */
    int test_line_count;
} Design;

/* Returns 0 after reporting what is wrong. */
int design_load(Design *d, const char *path);

int design_find_signal(const Design *d, const char *name); /* -1 if there is none */
/* "A[3]", or just "CLK" for a signal of a single bit. */
void design_net_name(const Design *d, int net, char *out, size_t cap);

#endif
