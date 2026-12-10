# Omafont

Design a monospaced pixel font, one glyph at a time, and export a font you can install.

![Omafont drawing the letters O, M, and A on the pixel grid while the specimen fills in, then paging through the built-in face and installing it](share/demo.gif)

The cell is the whole advance width, so leave a column empty if letters should not touch. The accent line is the baseline: the row letters sit on, counting from the top. It opens on Oma Pixel, a small face you can redraw; New starts from a blank cell. The specimen breaks on spaces, and the glyph list is drawn in the font itself. The glyphs before and after the one being drawn are ghosted beside the grid; click one to step to it. The window follows the language picked under Setup, Region, Language.

## Install

Omafont is built for [Omarchy](https://omarchy.org), and runs on any Linux desktop with Qt 6. On Arch:

```text
sudo pacman -S --needed base-devel cmake qt6-base qt6-declarative qt6-svg
git clone https://github.com/yamz8/omafont
cd omafont
bin/build
cmake --install build --prefix ~/.local
```

That puts Omafont in the app launcher. `bin/test` runs the tests.

## Shortcuts

| Key | Action |
| --- | --- |
| Space | Toggle the pixel under the cursor |
| Arrows | Move the cursor |
| Shift+Arrows | Move and paint |
| Tab | Switch between drawing and erasing |
| Delete | Erase the pixel under the cursor |
| A letter or mark | Jump to that glyph |
| Page Up / Page Down | Previous / next glyph |
| Left click, right click | Paint with the current tool, or with the other one |
| Ctrl+Backspace | Clear this glyph |
| Ctrl+I | Invert this glyph |
| Ctrl+H | Flip horizontally |
| Ctrl+Shift+H | Flip vertically |
| Alt+Arrows | Shift the glyph |
| Ctrl+Z | Undo |
| Ctrl+Shift+Z | Redo |
| Ctrl+N | New font |
| Ctrl+O | Open |
| Ctrl+S | Save |
| Ctrl+Shift+S | Save as |
| Ctrl+E | Export a TrueType or bitmap font |
| Ctrl+Shift+E | Install the font for this user |
| Ctrl+M | Font name and grid |
| ? | Show or hide the shortcuts |
| Q | Quit |

Q quits, and asks first when the font has unsaved changes, as closing the window does. Pick Q itself from the glyph list.

## Install the font

Ctrl+E writes a `.ttf` or a `.bdf`, chosen by the file name. Ctrl+Shift+E installs a TrueType file in `~/.local/share/fonts` and refreshes the font list. A program that was already open may need a restart before it sees the new face.

## Project files

A project is JSON. `columns` and `rows` are the cell, `baseline` is the row whose bottom edge is the baseline, and `glyphs` maps a code point to rows of `.` and `#`. Only glyphs with ink are stored.

## Command line

These need no display. `--json` prints the result, and a problem goes to stderr with exit status 1.

```text
omafont new face.omafont
omafont check face.omafont
omafont export face.omafont face.ttf
omafont open face.omafont
omafont skill install
```
