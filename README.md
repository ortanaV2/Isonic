<img width="1200" height="310" alt="Isonic_Banner" src="https://github.com/user-attachments/assets/086de0b7-fbd9-4f60-8ea4-4dc9483403e3" />

# Isonic: Computer Architecture Development Software

[![Build](https://github.com/ortanaV2/Isonic/actions/workflows/build.yml/badge.svg)](https://github.com/ortanaV2/Isonic/actions/workflows/build.yml)
[![Latest Release](https://img.shields.io/github/v/release/ortanaV2/Isonic)](https://github.com/ortanaV2/Isonic/releases/latest)
[![License: MIT](https://img.shields.io/github/license/ortanaV2/Isonic)](LICENSE)
![Platform: Windows](https://img.shields.io/badge/platform-Windows-0078D6)

Isonic is an application for designing and simulating computer architectures.
It combines schematic capture with live logic simulation, letting you build
circuits - from single gates up to full CPUs - out of wires and ICs and watch
signals propagate in real time.

Beyond off-the-shelf parts, Isonic lets you emulate your own real ICs: define
a chip's pinout and behavior once, and place it like any other component.
Multi-layer routing with vias, a per-net diagnostics overlay (bus conflicts,
floating pins, fan-out warnings), and a way to program an EEPROM's contents
directly all make Isonic a schematic-design foundation for PCB development,
pairing schematic entry with the groundwork for PCB layout and routing in one
tool.

## [Download latest Windows release](https://github.com/ortanaV2/Isonic/releases/download/v1.4.0/isonic-windows-x64-v1.4.0.zip)
<details>
<summary><strong>Manual download</strong></summary>

1. Go to [github.com/ortanaV2/Isonic/releases](https://github.com/ortanaV2/Isonic/releases)
2. Open the most recent release
3. Under **Assets**, download `isonic-windows-x64-<version>.zip`
4. Unzip it to any location
5. Run `isonic.exe`

</details>

<img alt="isonic_preview" src="https://github.com/user-attachments/assets/b2a6b4e1-e519-4317-b887-09c4faa04211" />

## Features

- **Realistic simulation** — every signal change takes as long as the ICs'
  datasheets say, so glitches, races and missed setup times do in Isonic what
  they would do on a board. See "Simulation" below.
- **Live diagnostics** — timing errors, bus conflicts, overwritten drivers,
  floating pins, and fan-out overloads are flagged automatically by an
  on-canvas diagnostics overlay.
- **Multi-layer routing** — organize wiring across any number of named,
  colored layers, connected with vias where they need to cross. Every layer
  named `GND` or `+5V` is a ground or power plane.
- **Self-tidying wires** — straight wires on the same layer that touch or
  overlap merge into one. A connection point only stays where three or more
  connections, a via, or an IC pin need it.
- **Memory editing** — the contents of an EEPROM or RAM can be viewed and edited
  directly, byte by byte, through a "Manage Data" panel, without wiring up
  its address/data/control pins, or filled from a text file.
- **Custom ICs** — new chips are added by defining their pinout and behavior
  once (see `src/ics/`); they then show up in the parts menu like any
  built-in part once they are listed in `src/taskbar.c`. The description and
  product link on the info card are part of the definition, too. Their delays go
  into `src/ic_timing.c`; without an entry there, they get typical HC values.
- **Annotations** — Section-Labeling draws a labeled, resizable, lockable
  rectangle to frame off part of a schematic; Text Label drops a single
  freestanding line of text — both purely organizational, with no effect on
  simulation.

## Building

Isonic targets Windows and requires a C11 compiler, SDL2, and SDL2_ttf
(`sdl2-config` must be on PATH) — MSYS2 UCRT64 is the intended environment.
In the UCRT64 shell (if `pacman -Syu` closes the window, reopen it and run it
again before continuing):

```
pacman -Syu
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,make,sdl2-compat,sdl2-ttf}
mingw32-make
```

Produces `isonic.exe`. `make run` builds and launches it, `make clean` removes
build artifacts.

## Files

Schematics save as `.isonic` files — a plain-text, versioned `key=value`
format that's safe to diff or read by hand. Settings (color theme, autosave
interval, Layers panel corner, drag selection, keybinds) persist to `%APPDATA%\Isonic\settings.ini`,
independent of any schematic file.

## Controls

- **Left click** — tool-dependent: place/draw with the active tool, or
  select/drag in Select mode
- **Ctrl + drag a wire end** — extend or shorten that wire together with every
  selected wire of the same orientation, by the same amount and at the same
  side (e.g. all right ends of a horizontal bus)
- **Ctrl + click** — add an item to the selection or remove it again; on a wire
  end it only adds
- **Right click** — delete whatever's under the cursor
- **Middle mouse drag** — pan the camera
- **Mouse wheel** — zoom (centered on the cursor), or scroll the Components menu,
  the Settings popup or the Manage Data panel
- **Mouse back/forward buttons** — undo/redo
- **W** — switch to the Wire tool
- **F** — switch to the Via tool
- **Space** — switch to Select mode
- **Q** — switch to the Input tool
- **E** — switch to the Output tool
- **T** — switch to the Text Label tool
- **R** — while an IC is pending placement (Components menu, Ctrl+C, or
  Ctrl+V), rotate it 90° counterclockwise before dropping it
- **1-9** — pick which layer new wires route on
- **Double middle-click** — reset the camera to its default position/zoom
- **Shift (hold)** — preview all layers at once; **Ctrl+Shift** toggles that
  preview locked on/off
- **Delete / Backspace** — delete the current selection, or whatever is under
  the cursor if nothing is selected
- **Escape** — finish typing a label (keeping its text), cancel the current
  action, close an open popup, or drop the selection
- **Ctrl+S** — save (falls through to Save As if the schematic has no path yet)
- **Ctrl+Z / Ctrl+Y** — undo / redo (**Ctrl+Shift+Z** also redoes)

All of the above (except the number keys, Delete/Backspace/Escape, and the
Shift/Ctrl+Shift layer-preview chord) can be rebound from the Settings popup.

Tools are also selectable from the taskbar at the top of the window (Select,
Wire, Via, Input, Output). The **Components** button opens a categorized,
fold-up parts menu — click a category to expand it, then click a part to
start placing it. Rest the cursor on a part to see its key features, what it is
typically used for and, for an obsolete one, its replacement. **View on DigiKey**
on that card opens its product page at DigiKey Austria in the browser. The parts:

- **Logic Gates** — AND (SN74HC08N), OR (SN74HC32N), NOT (SN74HCT04N,
  SN74HC540N), NAND (CD74HC00E), NOR (SN74HC02N), XOR (SN74HC86N)
- **Multiplexers** — 8:1 MUX (SN74HC151N), Dual 4:1 MUX (SN74HC153N)
- **Demultiplexers** — 1:8 DEMUX (CD74HCT238E)
- **Buffers** — Tri-State Buffer (SN74HC244N), Bus Transceiver (SN74HCT245N)
- **Latches** — D-Latch (TC74HC373APF)
- **Counters** — 12-Bit Binary Counter (SN74HC4040N), 4-Bit Loadable Counter
  (SN74HC163N)
- **Timers** — Timer (LMC555CN)
- **Memory** — EEPROM (AT28C64B-15PU), RAM (AS6C62256-55PCN)
- **Arithmetic** — 4-Bit Adder (CD74HC283E)
- **Obsolete** — parts replaced by one above, for existing schematics: NOT
  (CD74HC04E), NAND (SN74HC00N), Dual 1:4 DEMUX (CD4555BE), Timer (TLC555)

### Taskbar

- **File** — New Schematic, New Window, Open File, Import Schematic, Save,
  Save As, Close Window (prompts to save unsaved changes first)
- **Settings** — color theme, autosave frequency, Layers panel corner, drag
  selection, and keybind rebinding, with Save (lit while there are unsaved changes) and Reset
  Default. **Isonic** is the standard dark gray theme, **EDA** a black canvas
  with the same hues tuned to look like a PCB editor. The theme only changes how
  layer colors are displayed, never what is saved in a schematic. **Drag
  Selection** decides what the selection box picks up: with **Entire** only what
  lies completely inside it, with **Touch** anything it touches
- **Section-Labeling / Text Label** — a separate group to the right of
  Components, for framing and annotating a schematic rather than building
  it; see "Annotations" below
- **Manage Data** — appears when a single EEPROM or RAM is selected; opens a panel
  to view/edit its memory contents directly. A RAM forgets them when the file is
  closed. **Import** loads a `.txt`
  file with one byte per line as 8 binary digits (MSB first), starting
  at address 0; blank lines are skipped, and addresses past the end of the
  file keep their contents:

  ```
  11011001
  00000000
  00000100
  ```

### Annotations

**Section-Labeling** drags out a light-gray rectangle to frame off part of a
schematic, labeled at its top-right corner. In Select mode you can drag its
body to move it, drag any of its 4 corners to resize it, or double-click its
label to rename it — the small lock icon next to the label freezes all three
against accidental changes (a locked section can still be selected and
inspected, just not moved/resized/renamed, and stays out of Delete's way
too). Typing the label happens immediately after you draw the rectangle;
Enter, Escape or clicking elsewhere confirms it, confirming empty discards
the whole section.

**Text Label** places a single line of freestanding text with a click, and
starts you typing it immediately the same way. Double-click any placed label
to retype it. Neither tool draws anything electrical — both are purely for
keeping your bearings in a large schematic.

### Simulation

Time passes in Isonic as it does in reality, but every signal change is
calculated in picoseconds. Toggle an Input wire, and the change runs through the
circuit with the delays of the ICs on its way. Two paths that take different
times cause a glitch, and a latch that is open at that moment stores the wrong
data, just as on a board.

This is over long before you can see it, so whatever went wrong is marked at the
IC and in the bottom row next to the other warnings. Red means that data was
lost or may be wrong now, yellow that nothing was lost this time. Hover it for
an explanation. A mark stays until the circuit is edited.

| Mark | Meaning |
| --- | --- |
| Glitch | LE, CLK, CLR or WE had no valid level for a moment |
| Short Pulse | LE, CLK, CLR or WE changed back too fast |
| Setup Time | an input was not stable long enough before LE closed, CLK rose or a write ended |
| Hold Time | data changed too soon after LE closed |
| Recovery Time | CLK came too soon after CLR |
| Latch Overlap | two latches were open at once in passing, and data ran through both |
| Latch Feedback | a latch got its own output back while still open |
| Bus Overlap | two ICs drove a bus against each other for more than 50 ns |
| Address Timing, Write Ignored | an EEPROM or RAM write that doesn't follow the datasheet |
| RCO as Clock | RCO of a counter is wired to a clock input, where its brief pulses can count |
| Oscillation | a loop that never settles |

What a real chip leaves to chance, such as the bit a latch stores when its data
changes too late, is random here, too. Every IC also has its own speed, like
parts out of a bag. Both stay the same for the same circuit, so an error can be
repeated.

Latches, counters and RAMs wake up with random contents, different every time.
Placing one and opening a file count as switching the supply on, editing the
circuit doesn't. A circuit that has to start in a certain state needs a reset.

What isn't from a datasheet:

- Datasheets only give a typical and a maximum delay. ICs differ by up to 30 %
  from the typical one here, but never exceed the maximum. Where only a maximum
  is given (AT28C64B, AS6C62256), they take 67 to 100 % of it.
- A pulse shorter than 20 % of an output's delay is swallowed, one shorter than
  50 % is a glitch without a valid level.
- A few typical values are missing in the datasheets or given for another load.
  They are marked as assumed in `src/ic_timing.c`.
- Isonic has no resistors and capacitors, so a 555 timer without an outside signal
  at TRIG or THRES takes half a second per phase.

What isn't simulated: the pulses at RCO while a counter's outputs change, voltage
levels (HC and HCT inputs behave the same), the board itself (trace length, crosstalk, ground bounce,
missing decoupling capacitors), slow edges, and supply voltage or temperature.
An Input wire toggled by hand also never comes close to the highest clock
frequency of a circuit. No mark therefore doesn't mean that a board is guaranteed
to work.

### Layers panel

Docked below the taskbar (or centered on the left edge, if set in Settings):
lists every layer with its color, name, and position in the stack. Click a
row to make it the active layer for new wires, double-click a name to rename
it, use the reorder arrows or delete button, or add a new layer from the row
at the bottom. A layer can be deleted once no wire or via is on it.

The name decides what a layer is: every layer called `GND` drives its wires
low and every layer called `+5V` drives them high (upper/lower case doesn't
matter). Several layers of the same name form one net. Rename such a layer to
anything else and it becomes an ordinary signal layer.
