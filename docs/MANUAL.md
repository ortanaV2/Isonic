# Isonic User Manual

This manual describes how to operate Isonic. For an overview, build
instructions and how the simulation works, see the [README](../README.md).

- [Controls](#controls)
- [Taskbar](#taskbar)
- [Components](#components)
- [Settings](#settings)
- [Manage Data](#manage-data)
- [Annotations](#annotations)
- [Layers](#layers)

## Controls

### Mouse

| Input | Action |
| --- | --- |
| Left click / drag | Place or draw with the active tool; select or move in Select mode |
| `Ctrl` + click | Add an item to the selection or remove it again; on a wire end it only adds |
| `Ctrl` + drag a wire end | Extend or shorten that wire together with every selected wire of the same orientation, by the same amount and at the same side (e.g. all right ends of a horizontal bus) |
| Right click | Delete the item under the cursor |
| Middle mouse drag | Pan the camera |
| Double middle-click | Reset the camera to its default position and zoom |
| Mouse wheel | Zoom, centered on the cursor; over the Components menu, the Settings popup or the Manage Data panel, scroll |
| Back / forward button | Undo / redo |

### Keyboard

These keys are the defaults and can be changed in [Settings](#settings):

| Key | Action |
| --- | --- |
| `Space` | Select tool |
| `W` | Wire tool |
| `F` | Via tool |
| `Q` | Input tool |
| `E` | Output tool |
| `T` | Text Label tool |
| `R` | Rotate an IC 90° counterclockwise while placing it (from the Components menu, or after copying or pasting an IC) |
| `Ctrl+C` / `Ctrl+V` | Copy / paste the selection |
| `Ctrl+Z` / `Ctrl+Y` | Undo / redo; `Ctrl+Shift+Z` also redoes |
| `Ctrl+S` | Save; opens Save As if the schematic has no file yet |

These are fixed:

| Key | Action |
| --- | --- |
| `1`–`9` | Choose the layer new wires are routed on |
| `Shift` (hold) | Preview all layers at once |
| `Ctrl+Shift` | Lock that preview on or off |
| `Delete` / `Backspace` | Delete the selection, or the item under the cursor if nothing is selected |
| `Escape` | Finish typing a label (keeping its text), cancel the current action, close an open popup, or drop the selection |

## Taskbar

| Button | Purpose |
| --- | --- |
| **File** | New Schematic, New Window, Open File, Import Schematic, Save, Save As, Close Window (asks to save unsaved changes first) |
| **Settings** | Opens the [Settings](#settings) popup |
| **Select, Wire, Via, Input, Output** | Switch tools, like their keys |
| **Components** | Opens the [parts menu](#components) |
| **Section-Labeling, Text Label** | Frame and annotate a schematic, see [Annotations](#annotations) |
| **Manage Data** | Appears while a single EEPROM or RAM is selected, see [Manage Data](#manage-data) |

## Components

The **Components** button opens a parts menu sorted by category. Click a
category to expand it, then click a part to start placing it.

Rest the cursor on a part to see its key features, what it is typically used
for and, for an obsolete one, its replacement. **View on DigiKey** on that card
opens the product page at DigiKey Austria in the browser.

| Category | Parts |
| --- | --- |
| Logic Gates | AND (SN74HC08N), OR (SN74HC32N), NOT (SN74HCT04N, SN74HC540N), NAND (CD74HC00E), NOR (SN74HC02N), XOR (SN74HC86N) |
| Multiplexers | 8:1 MUX (SN74HC151N), Dual 4:1 MUX (SN74HC153N) |
| Demultiplexers | 1:8 DEMUX (CD74HCT238E) |
| Buffers | Tri-State Buffer (SN74HC244N), Bus Transceiver (SN74HCT245N) |
| Latches | D-Latch (TC74HC373APF) |
| Counters | 12-Bit Binary Counter (SN74HC4040N), 4-Bit Loadable Counter (SN74HC163N) |
| Timers | Timer (LMC555CN) |
| Memory | 8K x 8 EEPROM (AT28C64B-15PU), 32K x 8 RAM (AS6C62256-55PCN) |
| Arithmetic | 4-Bit Adder (CD74HC283E) |
| Obsolete | NOT (CD74HC04E), NAND (SN74HC00N), Dual 1:4 DEMUX (CD4555BE), Timer (TLC555) |

Obsolete parts are replaced by one of the others and only remain for existing
schematics.

## Settings

**Save** applies the changes and is lit while there are unsaved ones. **Reset
Default** restores the defaults.

| Setting | Effect |
| --- | --- |
| Autosave | Interval in minutes, 0 turns it off. Only schematics that already have a file are saved |
| Color Theme | **Isonic** is the standard dark gray theme, **EDA** a black canvas with the same hues tuned to look like a PCB editor. A theme only changes how layer colors are displayed, never what is saved in a schematic |
| Layers Panel Position | Docks the [Layers panel](#layers) on the left or right |
| Error/Warning Chips | Shows or hides the row of errors and warnings at the bottom |
| Error/Warning Hover Descriptions | Shows or hides the explanation when hovering an error or warning |
| Dragging Connections | With **Stay**, attached wires and vias follow an item that is moved. With **Detach**, they stay where they are |
| Drag Selection | With **Entire**, the selection box picks up only what lies completely inside it, with **Touch** anything it touches |
| Keybind Settings | Rebinds the keys listed under [Keyboard](#keyboard) |

## Manage Data

Select a single EEPROM or RAM and click **Manage Data** to view and edit its
contents directly. A RAM forgets them when the file is closed.

**Import** loads a `.txt` file with one byte per line as 8 binary digits (MSB
first), starting at address 0. Blank lines are skipped, and addresses past the
end of the file keep their contents:

```
11011001
00000000
00000100
```

## Annotations

Annotations help to keep your bearings in a large schematic. They have no
effect on the simulation.

### Section-Labeling

Drag out a rectangle to frame off part of a schematic, then type its label,
which appears at the top-right corner. Enter, Escape or clicking elsewhere
confirms it; confirming an empty label discards the section.

In Select mode, drag the body to move a section, drag a corner to resize it, or
double-click the label to rename it. Hovering a section shows a lock icon next to
its label that protects it against accidental changes: while locked, it can't be
selected, moved, resized, renamed or deleted.

### Text Label

Click to place a single line of freestanding text and type it right away.
Double-click a label to change it.

## Layers

The Layers panel lists every layer with its color, name and position in the
stack. It is docked below the taskbar on the right, or centered on the left edge
if set in [Settings](#settings).

- Click a row to make it the active layer for new wires.
- Double-click a name to rename the layer.
- Use the arrows to reorder layers and the row at the bottom to add one. A
  schematic can have up to 9 layers.
- A layer can be deleted once no wire or via is on it. The last one always stays.

The name decides what a layer is: every layer called `GND` drives its wires low
and every layer called `+5V` drives them high (upper/lower case doesn't matter).
Several layers of the same name form one net. Rename such a layer to anything
else and it becomes an ordinary signal layer.
