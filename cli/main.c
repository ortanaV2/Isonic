#include <stdio.h>
#include <string.h>
#include "design.h"
#include "layout.h"
#include "netcheck.h"
#include "report.h"
#include "router.h"
#include "svg.h"
#include "testbench.h"
#include "../src/ic_memory.h"
#include "../src/schematic_io.h"

#define IC_LIST(X) \
    X(as6c62256) X(at28c64b) X(cd4555) X(cd74hc04) X(cd74hc283) X(cd74hct238) X(sn74hc00) X(sn74hc02) X(sn74hc08) \
    X(sn74hc32) X(sn74hc86) X(sn74hc151) X(sn74hc153) X(sn74hc163) X(sn74hc244) X(sn74hc4040) X(sn74hc540) \
    X(sn74hct245) X(tc74hc373) X(tlc555)

/* The same ICs as in src/main.c. A new one has to be added here, too. */
#define DECLARE(ic) void ic_##ic##_register(void);
IC_LIST(DECLARE)

static Design g_design;
static Circuit g_circuit;

typedef struct {
    const char *path, *section;
} Source;

static Circuit *load(void *user) {
    const Source *s = user;
    for (int i = 0; i < g_circuit.component_high_water; i++) ic_memory_release(&g_circuit.components[i]);
    Camera camera;
    camera_init(&camera);
    if (!schematic_load(&g_circuit, &camera, s->path, NULL, 0)) {
        report(REPORT_ERROR, "cannot load %s", s->path);
        return NULL;
    }
    if (s->section != NULL && !layout_keep_section(&g_circuit, s->section)) {
        report(REPORT_ERROR, "%s has no section \"%s\"", s->path, s->section);
        return NULL;
    }
    return &g_circuit;
}

/* Everything there is to check. Uses the file, not what the router just made,
   so a file built by hand goes through exactly the same checks. */
static void check(Source *s) {
    static Binding binding;
    if (load(s) == NULL) return;
    layout_check(&g_circuit);
    if (netcheck(&g_design, &g_circuit, &binding)) testbench_run(&g_design, &binding, load, s);
}

/* Without a design there is only the layout to check, section by section. */
static void lint(Source *s) {
    if (load(s) == NULL) return;
    static char labels[MAX_SECTIONS][SECTION_LABEL_MAX_LEN + 1];
    int count = 0;
    for (int i = 0; i < g_circuit.section_high_water; i++) {
        if (g_circuit.sections[i].in_use) strcpy(labels[count++], g_circuit.sections[i].label);
    }
    if (s->section != NULL || count == 0) {
        layout_check(&g_circuit);
        return;
    }
    for (int i = 0; i < count; i++) {
        printf("section %s\n", labels[i]);
        s->section = labels[i];
        if (load(s) != NULL) layout_check(&g_circuit);
    }
}

static void print_summary(void) {
    int wires = 0, vias = 0, x0 = 1000000, x1 = -1000000;
    for (int i = 0; i < g_circuit.wire_high_water; i++) {
        const Wire *w = &g_circuit.wires[i];
        if (!w->in_use) continue;
        wires++;
        if (w->from_x < x0) x0 = w->from_x;
        if (w->from_x > x1) x1 = w->from_x;
    }
    for (int i = 0; i < g_circuit.via_high_water; i++) vias += g_circuit.vias[i].in_use;
    printf("%d ICs, %d wires, %d vias, %d cells wide\n", g_design.ic_count, wires, vias, x1 - x0);
}

static void print_ic(const char *name) {
    static const char *directions[] = { "in", "out", "supply", "in/out" };
    const IC_Def *def = ic_registry_get(name);
    if (def == NULL) return;
    printf("%s: %s\n", def->name, def->info != NULL ? def->info->kind : "");
    for (int i = 0; i < def->pin_count; i++) {
        printf("  %d %s (%s%s)", def->pins[i].pin_number, def->pins[i].name, directions[def->pins[i].direction],
               def->pins[i].decorative ? ", not simulated" : "");
    }
    printf("\n");
}

static int usage(void) {
    fprintf(stderr,
            "isonic-cli build DESIGN OUT.isonic            place, wire, save and check a design\n"
            "isonic-cli check DESIGN FILE.isonic [SECTION] check an existing schematic against a design\n"
            "isonic-cli lint FILE.isonic [SECTION]         check only the layout\n"
            "isonic-cli netlist FILE.isonic [SECTION]      print what is connected\n"
            "isonic-cli svg FILE.isonic OUT.svg            draw a picture\n"
            "isonic-cli ics                                list all ICs and their pins\n");
    return 2;
}

int main(int argc, char **argv) {
#define REGISTER(ic) ic_##ic##_register();
    IC_LIST(REGISTER)
    const char *command = argc > 1 ? argv[1] : "";
    if (strcmp(command, "ics") == 0 && argc == 2) {
        static const char *names[] = {
            "AS6C62256-55PCN", "AT28C64B-15PU", "CD4555BE", "CD74HC00E", "CD74HC04E", "CD74HC283E", "CD74HCT238E", "LMC555CN",
            "SN74HC00N", "SN74HC02N", "SN74HC08N", "SN74HC151N", "SN74HC153N", "SN74HC163N", "SN74HC244N", "SN74HC32N",
            "SN74HC4040N", "SN74HC540N", "SN74HC86N", "SN74HCT04N", "SN74HCT245N", "TC74HC373APF", "TLC555",
        };
        for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) print_ic(names[i]);
        return 0;
    }
    if (strcmp(command, "build") == 0 && argc == 4) {
        if (design_load(&g_design, argv[2]) && router_build(&g_design, &g_circuit)) {
            Camera camera;
            camera_init(&camera);
            print_summary();
            if (!schematic_save(&g_circuit, &camera, argv[3])) {
                report(REPORT_ERROR, "cannot write %s", argv[3]);
            } else {
                Source s = { argv[3], NULL };
                check(&s);
            }
        }
    } else if (strcmp(command, "check") == 0 && (argc == 4 || argc == 5)) {
        Source s = { argv[3], argc == 5 ? argv[4] : NULL };
        if (design_load(&g_design, argv[2])) check(&s);
    } else if (strcmp(command, "lint") == 0 && (argc == 3 || argc == 4)) {
        Source s = { argv[2], argc == 4 ? argv[3] : NULL };
        lint(&s);
    } else if (strcmp(command, "netlist") == 0 && (argc == 3 || argc == 4)) {
        Source s = { argv[2], argc == 4 ? argv[3] : NULL };
        if (load(&s) != NULL) netcheck_print(&g_circuit);
        return report_count(REPORT_ERROR) > 0;
    } else if (strcmp(command, "svg") == 0 && argc == 4) {
        Source s = { argv[2], NULL };
        if (load(&s) != NULL && !svg_write(&g_circuit, argv[3])) report(REPORT_ERROR, "cannot write %s", argv[3]);
        return report_count(REPORT_ERROR) > 0;
    } else {
        return usage();
    }
    printf("%s: %d errors, %d warnings\n", report_count(REPORT_ERROR) > 0 ? "FAILED" : "OK", report_count(REPORT_ERROR), report_count(REPORT_WARNING));
    return report_count(REPORT_ERROR) > 0;
}
