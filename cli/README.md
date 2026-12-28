# isonic-cli

Builds Isonic schematics from a description without any coordinates, and checks
schematics no matter who drew them. It uses Isonic's own netlist, simulation and
diagnostics, but opens no window and needs no SDL, so it also runs on Linux.

```
make cli
./isonic-cli build cli/examples/program-counter.circuit counter.isonic
```

| Command | Purpose |
| --- | --- |
| `build DESIGN OUT.isonic` | place, wire, save and check a design |
| `check DESIGN FILE.isonic [SECTION]` | check an existing schematic against a design |
| `lint FILE.isonic [SECTION]` | check only the layout, section by section |
| `netlist FILE.isonic [SECTION]` | print what is connected to what |
| `svg FILE.isonic OUT.svg` | draw a picture |
| `ics` | list all ICs and their pins |

The exit code is 0 only if there are no errors. `build` writes the file even if a
check fails, to be able to look at it.

## Working on a new circuit

1. Look up the pins with `isonic-cli ics`.
2. Write the design **including its tests**. Without tests, only the wiring is
   checked, not whether the circuit does what it should.
3. Run `build`, read the errors, change the design and repeat until it says `OK`.
4. Read the warnings and look at the picture from `svg`.

## Design files

`#` starts a comment. ICs are placed from left to right in the order of the file.

```
title AND-Gate-Module

ic U1 SN74HC08N

control WE "Write-Enable (active-low)"
wire R 8
bus Y 8 "Main-Bus"
input A 8 "Input-A"

connect A[0..3] U1.1A U1.2A U1.3A U1.4A
connect GND U1.1B
```

| Keyword | Meaning |
| --- | --- |
| `title TEXT` | label of the section around the module |
| `ic NAME TYPE` | an IC. Its supply pins are connected automatically |
| `control NAME [WIDTH] ["LABEL"]` | Input terminals on the left, in the control wires |
| `status NAME [WIDTH] ["LABEL"]` | Output terminals on the left, in the control wires |
| `wire NAME [WIDTH]` | connection inside of the module, in the interconnect bus |
| `bus NAME [WIDTH] ["LABEL"]` | Output terminals on the left, in the main bus. ICs may also read from it |
| `input NAME [WIDTH] ["LABEL"]` | Input terminals on the right, in the input bus |
| `connect NAME PINS...` | one pin per bit starting with bit 0, or any number of pins if NAME has one bit |
| `connect NAME[BIT] PINS...` | any number of pins on this bit |
| `connect NAME[FROM..TO] PINS...` | one pin per bit |
| `connect GND PINS...`, `connect +5V PINS...` | tie pins to a level. All unused inputs need this |
| `unused NAME[BIT]` | a bit of an `input` that is meant to have no connection. Only its terminal is drawn |
| `data IC ADDRESS = BYTE BYTE ...` | contents of an EEPROM |

A pin is `U1.1A`, or `U1.#1` by its number.

## Tests

Everything from the first `test` on. Every test starts with all inputs low. If
the circuit has latches, counters or RAMs, it runs five times, each time with
other random contents after power-up, so a missing reset shows.

| Statement | Meaning |
| --- | --- |
| `test NAME` | starts a test |
| `set NAME = VALUE, ...` | changes signals at the same moment, then lets the circuit settle. A `bus` is driven from outside from then on |
| `release NAME` | stops driving a `bus` |
| `pulse NAME` | changes a signal of one bit and changes it back |
| `expect VALUE` | fails if it is 0, or if it uses a bit that is neither high nor low |
| `expect NAME is Z` | fails if anything drives the signal |
| `loop NAME FROM TO` ... `end` | NAME is a signal, which is set each time, or a variable |
| `let NAME = VALUE` | sets a variable |
| `wait FRAMES` | lets time pass, 1/60 s per frame |

Values are made of numbers (`10`, `0x0A`, `0b1010`), signals, single bits (`A[3]`),
variables, `random` and the operators of C. One difference: comparisons bind more
loosely than `&`, `^` and `|`, so `Y == A + B & 0xFF` means `Y == ((A + B) & 0xFF)`.

Timing errors such as glitches and missed setup times, and signals driven high and
low at once, are reported during all tests.

## Layout rules

From top to bottom: +5V, ICs (lower edges aligned), GND, control wires,
interconnect bus, main bus, input bus.

| Rule | Violation |
| --- | --- |
| Different nets never touch on the same layer, at a pin or at a via. Isonic itself ignores crossing wires, on a board they are short circuits | error |
| No diagonal wires and none across an IC | error |
| The zones are in the order above | error |
| Every supply pin is connected to GND or +5V, which Isonic doesn't check | error |
| Every input is driven by something | error |
| +5V runs above the ICs, GND below them, lower edges are aligned | warning |
| Below the control wires, TOP is horizontal and BOTTOM vertical | warning |
| No wire ends in nothing | warning |

Next to the ICs a wire may leave its usual layer if this saves vias and gets in
nobody's way. `build` only does this for signals of one bit, e.g. the ADD/SUB mode
in `examples/adder-subtractor.circuit`. If such a wire touches another one, it is
routed the usual way instead.

## Limits

- All ICs of a module are in one row. There is no command that joins several
  modules to a larger schematic yet.
- The order of the ICs is up to the design. It decides how long the wires get.
- `check` and `lint` expect the four default layers. `check` matches ICs from left
  to right, so they have to be in the same order as in the design.
- A new IC in `src/ics/` also has to be added in `cli/main.c`.
