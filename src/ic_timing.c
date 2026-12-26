#include <stddef.h>
#include <string.h>
#include "ic_timing.h"

/* Conditions: typ is 25 degC, max is -40..85 degC, both at 4.5 V and 50 pF
   unless a comment says otherwise. 4.5 V is the slow end of a 5 V +-10 %
   supply. Requirements (setup, hold, pulse widths) are the -40..85 degC values.
   Behind each entry's last line is the datasheet its numbers are from. */
static const IC_Timing k_timing[] = {
    {
        .ic_name = "SN74HC00N", .model = TIMED_GATE,
        .arcs = { { ANY_PIN, ANY_PIN, { 9, 23 }, { 0, 0 }, { 0, 0 } } },
        .cin = 3, /* TI SN74HC00 */
    },
    {
        .ic_name = "CD74HC00E", .model = TIMED_GATE,
        .arcs = { { ANY_PIN, ANY_PIN, { 7, 23 }, { 0, 0 }, { 0, 0 } } },
        .cin = 3, /* TI CD74HC00 */
        /* assumed: typical delay is only given for 15 pF at 5 V, input capacitance only as a maximum */
    },
    {
        .ic_name = "SN74HC02N", .model = TIMED_GATE,
        .arcs = { { ANY_PIN, ANY_PIN, { 9, 23 }, { 0, 0 }, { 0, 0 } } },
        .cin = 3, /* TI SN74HC02 */
    },
    {
        .ic_name = "SN74HC08N", .model = TIMED_GATE,
        .arcs = { { ANY_PIN, ANY_PIN, { 10, 25 }, { 0, 0 }, { 0, 0 } } },
        .cin = 3, /* TI SN74HC08 */
    },
    {
        .ic_name = "SN74HC32N", .model = TIMED_GATE,
        .arcs = { { ANY_PIN, ANY_PIN, { 10, 25 }, { 0, 0 }, { 0, 0 } } },
        .cin = 3, /* TI SN74HC32 */
    },
    {
        .ic_name = "SN74HC86N", .model = TIMED_GATE,
        .arcs = { { ANY_PIN, ANY_PIN, { 12, 25 }, { 0, 0 }, { 0, 0 } } },
        .cin = 3, /* TI SN74HC86 */
    },
    {
        .ic_name = "CD74HC04E", .model = TIMED_GATE,
        .arcs = { { ANY_PIN, ANY_PIN, { 6, 21 }, { 0, 0 }, { 0, 0 } } },
        .cin = 3, /* TI CD74HC04 */
        /* assumed: typical delay is only given for 15 pF at 5 V */
    },
    {
        .ic_name = "SN74HCT04N", .model = TIMED_GATE,
        .arcs = { { ANY_PIN, ANY_PIN, { 14, 25 }, { 0, 0 }, { 0, 0 } } },
        .cin = 3, /* TI SN74HCT04 */
    },
    {
        .ic_name = "SN74HC540N", .model = TIMED_GATE,
        .arcs = {
            { PIN_BIT(1) | PIN_BIT(19), ANY_PIN, { 15, 38 }, { 15, 38 }, { 18, 38 } },
            { ANY_PIN & ~(PIN_BIT(1) | PIN_BIT(19)), ANY_PIN, { 10, 25 }, { 0, 0 }, { 0, 0 } },
        },
        .select_pins = PIN_BIT(1) | PIN_BIT(19),
        .cin = 3, .cout = 10, /* TI SN74HC540 */
    },
    {
        .ic_name = "SN74HC244N", .model = TIMED_GATE,
        .arcs = {
            { PIN_BIT(1) | PIN_BIT(19), ANY_PIN, { 15, 38 }, { 15, 38 }, { 15, 38 } },
            { ANY_PIN & ~(PIN_BIT(1) | PIN_BIT(19)), ANY_PIN, { 13, 29 }, { 0, 0 }, { 0, 0 } },
        },
        .select_pins = PIN_BIT(1) | PIN_BIT(19),
        .cin = 3, .cout = 10, /* TI SN74HC244 */
    },
    {
        .ic_name = "SN74HCT245N", .model = TIMED_GATE,
        .arcs = {
            { PIN_BIT(1) | PIN_BIT(19), ANY_PIN, { 25, 58 }, { 25, 58 }, { 26, 50 } },
            { ANY_PIN & ~(PIN_BIT(1) | PIN_BIT(19)), ANY_PIN, { 16, 28 }, { 0, 0 }, { 0, 0 } },
        },
        .select_pins = PIN_BIT(1) | PIN_BIT(19),
        .cin = 3, .cout = 10, /* TI SN74HCT245 */
        /* assumed: DIR takes as long as OE, the datasheet only has OE. The same goes for the capacitance of A and B */
    },
    {
        .ic_name = "SN74HC151N", .model = TIMED_GATE,
        .arcs = {
            { PIN_BIT(9) | PIN_BIT(10) | PIN_BIT(11), ANY_PIN, { 30, 63 }, { 0, 0 }, { 0, 0 } },
            { PIN_BIT(7), ANY_PIN, { 15, 32 }, { 0, 0 }, { 0, 0 } },
            { ANY_PIN & ~(PIN_BIT(7) | PIN_BIT(9) | PIN_BIT(10) | PIN_BIT(11)), ANY_PIN, { 23, 49 }, { 0, 0 }, { 0, 0 } },
        },
        .select_pins = PIN_BIT(7) | PIN_BIT(9) | PIN_BIT(10) | PIN_BIT(11),
        .cin = 3, /* TI SN74HC151 */
    },
    {
        .ic_name = "SN74HC153N", .model = TIMED_GATE,
        .arcs = {
            { PIN_BIT(2) | PIN_BIT(14), ANY_PIN, { 21, 38 }, { 0, 0 }, { 0, 0 } },
            { PIN_BIT(1) | PIN_BIT(15), ANY_PIN, { 11, 24 }, { 0, 0 }, { 0, 0 } },
            { ANY_PIN & ~(PIN_BIT(1) | PIN_BIT(2) | PIN_BIT(14) | PIN_BIT(15)), ANY_PIN, { 17, 35 }, { 0, 0 }, { 0, 0 } },
        },
        .select_pins = PIN_BIT(1) | PIN_BIT(2) | PIN_BIT(14) | PIN_BIT(15),
        .cin = 3, /* TI SN74HC153 */
    },
    {
        .ic_name = "CD74HCT238E", .model = TIMED_GATE,
        .arcs = {
            { PIN_BIT(1) | PIN_BIT(2) | PIN_BIT(3), ANY_PIN, { 14, 44 }, { 0, 0 }, { 0, 0 } },
            { PIN_BIT(4) | PIN_BIT(5) | PIN_BIT(6), ANY_PIN, { 16, 50 }, { 0, 0 }, { 0, 0 } },
        },
        .select_pins = PIN_BIT(1) | PIN_BIT(2) | PIN_BIT(3) | PIN_BIT(4) | PIN_BIT(5) | PIN_BIT(6),
        .cin = 5, /* TI CD74HCT238 */
        /* assumed: typical address delay is given for 15 pF at 5 V, typical enable delay is estimated */
    },
    {
        /* the slow end is the 125 degC value, there is none for 85 degC */
        .ic_name = "CD4555BE", .model = TIMED_GATE,
        .arcs = {
            { PIN_BIT(2) | PIN_BIT(3) | PIN_BIT(13) | PIN_BIT(14), ANY_PIN, { 220, 594 }, { 0, 0 }, { 0, 0 } },
            { PIN_BIT(1) | PIN_BIT(15), ANY_PIN, { 200, 540 }, { 0, 0 }, { 0, 0 } },
        },
        .select_pins = PIN_BIT(1) | PIN_BIT(2) | PIN_BIT(3) | PIN_BIT(13) | PIN_BIT(14) | PIN_BIT(15),
        .cin = 5, /* Renesas CD4555BMS */
        /* assumed: typical delay is estimated as half of the 25 degC maximum */
    },
    {
        /* C0 to S1..S4 and C4, A/B to C4, A/B to S1..S4 */
        .ic_name = "CD74HC283E", .model = TIMED_GATE,
        .arcs = {
            { PIN_BIT(7), PIN_BIT(4), { 13, 40 }, { 0, 0 }, { 0, 0 } },
            { PIN_BIT(7), PIN_BIT(1), { 15, 45 }, { 0, 0 }, { 0, 0 } },
            { PIN_BIT(7), PIN_BIT(13) | PIN_BIT(9), { 16, 49 }, { 0, 0 }, { 0, 0 } },
            { PIN_BIT(7), PIN_BIT(10), { 19, 58 }, { 0, 0 }, { 0, 0 } },
            { ANY_PIN & ~PIN_BIT(7), PIN_BIT(9), { 16, 49 }, { 0, 0 }, { 0, 0 } },
            { ANY_PIN & ~PIN_BIT(7), ANY_PIN & ~PIN_BIT(9), { 18, 53 }, { 0, 0 }, { 0, 0 } },
        },
        .cin = 5, /* TI CD74HC283 */
        /* assumed: typical delays are only given for 15 pF at 5 V */
    },
    {
        .ic_name = "TC74HC373APF", .model = TIMED_LATCH,
        .arcs = {
            { PIN_BIT(1), ANY_PIN, { 13, 31 }, { 13, 31 }, { 14, 31 } }, /* OE */
            { ANY_PIN & ~PIN_BIT(1), ANY_PIN, { 14, 31 }, { 13, 31 }, { 14, 31 } }, /* LE and D are equally fast */
        },
        .setup = 13, .hold = 5, .width = 19,
        .cin = 5, .cout = 10, /* Toshiba TC74HC373AP */
    },
    {
        /* first arc: CLK to Q1, second: each further stage, third: CLR */
        .ic_name = "SN74HC4040N", .model = TIMED_COUNTER,
        .arcs = {
            { PIN_BIT(10), ANY_PIN, { 16, 38 }, { 0, 0 }, { 0, 0 } },
            { 0, ANY_PIN, { 8, 19 }, { 0, 0 }, { 0, 0 } },
            { PIN_BIT(11), ANY_PIN, { 17, 35 }, { 0, 0 }, { 0, 0 } },
        },
        .width = 23, .clear_width = 18, .clear_recovery = 15,
        .cin = 3, /* TI SN74HC4040 */
        /* assumed: the delay from one stage to the next is taken from the CD74HC4040, its typical value is estimated */
    },
    {
        /* CLK to RCO, CLK to Q, ENT to RCO */
        .ic_name = "SN74HC163N", .model = TIMED_SYNC_COUNTER,
        .arcs = {
            { PIN_BIT(2), PIN_BIT(15), { 24, 54 }, { 0, 0 }, { 0, 0 } },
            { PIN_BIT(2), PIN_BIT(11) | PIN_BIT(12) | PIN_BIT(13) | PIN_BIT(14), { 25, 51 }, { 0, 0 }, { 0, 0 } },
            { PIN_BIT(10), PIN_BIT(15), { 17, 49 }, { 0, 0 }, { 0, 0 } },
        },
        .setup = 38, .clear_setup = 40, .load_setup = 34, .enable_setup = 43, .width = 20, /* hold: 0 */
        .cin = 3, /* TI SN74HC163 */
    },
    {
        .ic_name = "TLC555", .model = TIMED_TIMER,
        .arcs = { { ANY_PIN, ANY_PIN, { 200, 400 }, { 200, 400 }, { 200, 400 } } },
        .cin = 3, /* TI TLC555 */
        /* assumed: the whole delay. The period without an RC network is TIMER_HALF_PERIOD in sim.c */
    },
    {
        .ic_name = "LMC555CN", .model = TIMED_TIMER,
        .arcs = { { ANY_PIN, ANY_PIN, { 150, 300 }, { 150, 300 }, { 150, 300 } } },
        .cin = 3, /* TI LMC555 */
        /* assumed: the maximum, and that everything takes as long as TRIG to OUT. For the period see TLC555 */
    },
    {
        /* first arc: address, then CE, then OE (disable: tDF) */
        .ic_name = "AT28C64B-15PU", .model = TIMED_EEPROM,
        .arcs = {
            { ANY_PIN, ANY_PIN, { 0, 150 }, { 0, 0 }, { 0, 0 } },
            { PIN_BIT(20), ANY_PIN, { 0, 150 }, { 0, 150 }, { 0, 50 } },
            { PIN_BIT(22), ANY_PIN, { 0, 70 }, { 0, 70 }, { 0, 50 } },
        },
        .setup = 50, .width = 100, .address_setup = 10, .address_hold = 50, .write_cycle_ms = 10,
        .cin = 4, .cout = 8, /* Microchip AT28C64B-15 */
        /* assumed: nothing, but there are no typical times, see timing_pick_ns */
    },
    {
        /* first arc: address (tAA), then CE (tACE, disable: tCHZ), then OE (tOE, disable: tOHZ/tWHZ) */
        .ic_name = "AS6C62256-55PCN", .model = TIMED_RAM,
        .arcs = {
            { ANY_PIN, ANY_PIN, { 0, 55 }, { 0, 0 }, { 0, 0 } },
            { PIN_BIT(20), ANY_PIN, { 0, 55 }, { 0, 55 }, { 0, 20 } },
            { PIN_BIT(22), ANY_PIN, { 0, 30 }, { 0, 30 }, { 0, 20 } },
        },
        .setup = 25, .width = 45, .write_valid = 50, .output_hold = 10, /* address setup, all holds: 0 */
        .cin = 6, .cout = 8, /* Alliance AS6C62256-55 */
        /* assumed: after a write the data is back as fast as after OE. No typical times, see timing_pick_ns */
    },
};

/* Typical HC values. */
static const IC_Timing k_generic = {
    .ic_name = "", .model = TIMED_GATE,
    .arcs = { { ANY_PIN, ANY_PIN, { 12, 30 }, { 15, 38 }, { 15, 38 } } },
    .cin = 5,
};

const IC_Timing *ic_timing_get(const char *ic_name) {
    for (size_t i = 0; i < sizeof(k_timing) / sizeof(k_timing[0]); i++) {
        if (strcmp(k_timing[i].ic_name, ic_name) == 0) return &k_timing[i];
    }
    return &k_generic;
}

float timing_pick_ns(DelayRange d, float speed) {
    float low = d.typ > 0 ? 0.7f * d.typ : 0.67f * d.max;
    float high = d.typ > 0 && 1.3f * d.typ < d.max ? 1.3f * d.typ : d.max;
    return low + speed * (high - low);
}
