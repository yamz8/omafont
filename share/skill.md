---
name: omafont
description: Design a monospaced pixel font and export TrueType or BDF. Use when asked to create or edit an Omafont project, export a font, or check a .omafont file.
---

# Omafont

Omafont designs a monospaced pixel font for printable ASCII and exports a font that can be installed.

Commands need no display. Each accepts `--json` where it prints a result, and exits 0 or 1 with errors on stderr.

- `omafont new <file.omafont>` starts a project from the built-in face.
- `omafont check <file.omafont>` validates a project and reports its grid and how many glyphs have ink.
- `omafont export <file.omafont> <out.ttf>` writes a TrueType font. A `.bdf` extension writes a bitmap font instead.
- `omafont open <file.omafont>` opens the editor.

A project is JSON. `columns` and `rows` are the cell, `baseline` is the row whose bottom edge is the baseline, counting from the top, and `glyphs` maps a code point to rows of `.` and `#`. Only glyphs with ink are stored. The advance width is the whole cell, so leave a column empty if letters should not touch.
