# palimPEGA1A

An EGA-class video controller for FPGA recreations of the Amstrad PC1640,
written in SystemVerilog. It models the PEGA1A chip behind that machine's
internal graphics adapter.

**License: [GPL-3.0-or-later](LICENSE).** It is free software, and any core
that includes it has to be distributed with its source under the same terms.

"PEGA1A" is the name of the original Paradise Systems part and is used only to
say what this component models. This project is not affiliated with or
endorsed by Paradise Systems, Western Digital or Amstrad, and it contains no
ROM, font or documentation of theirs.

It was first written inside a PC1640 core and later pulled out into its own
project. It does not depend on that core, its CPU or any FPGA board.

## Version

0.1.0

The tag `v0.1.0` of this repository marks the commit of this version. Its RTL is
the one of commit `d11e213` of `palimPEGA1A-dev`, the development repository.

## Status

This is a first, experimental release. The modules pass their own simulation
tests. Those tests check the behaviour the author implemented from the
documents listed in [NOTICE.md](NOTICE.md); they are not a comparison against
a real chip, and nothing here claims to be a complete or exact replacement
for one.

Everything in this repository is simulation. Fitting, timing and testing on a
board are the job of the core that uses the controller.

## How it was made

This component was made with generative AI through agentic development: AI coding
agents did the work under the author's direction.

The tests in this repository are the evidence that it works.

## Experimental, no warranty

Treat this as an experimental project for retrocomputing and learning. It is
not ready for production use and is not meant for commercial, industrial or
safety-related designs.

As the GPL says, it comes with no warranty of any kind. If you use it, you do
so at your own risk, and the author accepts no responsibility for the results.

## What it does

The controller takes the video I/O ports and the video memory window of the
PC, and produces pixels and sync. It contains:

- the register sets (sequencer, graphics, attribute, CRTC and the extended and
  CGA/MDA/Hercules compatibility registers);
- the planar write logic and the mapping from CPU addresses to the four planes;
- raster timing, the text and graphics renderer, cursor and split screen;
- light pen and vertical interrupt status;
- storage for the loaded text font, in one of two forms (see below).

It does not contain the video memory, the adapter ROM, the motherboard switch
latch, the interrupt controller or anything that depends on a display: your
core provides those.

## Using it in a core

The top module is `palim_pega1a_iga`, in `rtl/palim_pega1a_iga.sv`. The files
to compile are listed in `rtl/native.f`. It uses a single clock and a
synchronous reset.

| Setting | Values |
| --- | --- |
| `FONT_CACHE` | 0 keeps a full copy of the font plane inside the module; 1 keeps a small cache and reads glyph rows from your video memory |
| Clock | 48 MHz: the raster dividers assume it |
| Video memory | 65,536 words of 32 bits, one byte per plane, supplied by your core |

A few things to know before wiring it up:

- CPU, video memory and scan accesses use ready/valid handshakes. Hold a
  request until it is accepted and a reply until it is taken.
- The CPU memory port and the scan port must reach the same video memory.
- Changing the clock frequency changes the raster frequencies.
- RGB, sync and beam position describe the native raster. Scan doubling,
  scalers and on-screen menus belong outside the component.

[docs/interface.md](docs/interface.md) describes the ports and handshakes.

`rtl/all.f` also lists `palim_pega1a_frontend`, an early experiment with the
registers and planar logic only. It is kept for its test and is not part of
the controller.

## Testing

You need Python 3.10 or later, Verilator 5, a C++20 compiler and GNU make. The
tests need no BIOS, font ROM or disk image: patterns and glyphs are made up by
the tests. Development is done on Windows with MSYS2 UCRT64; other platforms
should work but are not tested.

```sh
python tools/run_tests.py --all --output build/all
python tools/run_tests.py --negative mode1-mask --output build/negative-mode1
```

The first command runs the eight test suites. The second breaks the design on
purpose and checks that the tests notice; `component.json` lists six such
controls. Each `--output` directory has to be new and inside `build/`. If
Verilator is not on your PATH, use `--verilator-root`; `--make` selects GNU
make.

## What is and is not covered

- The tests cover planar addressing and write modes, the documented register
  behaviour, text and raster rules, cursor and split screen, glyph bank
  selection and both font storage forms.
- Undocumented extensions, exact analog and memory timing, and behaviour only
  a real chip could confirm are not covered.
- The reports in `docs/pega1a-*.md` separate what the documents say, what is
  implemented and what is still a guess. Some are in Spanish.

## License

Copyright (c) 2026 rtzor (Palimbit).

palimPEGA1A is released under the
[GNU General Public License, version 3 or later](LICENSE)
(GPL-3.0-or-later). That is the only license it is offered under.

In practice: if you distribute an FPGA core that includes this controller, the
core has to be distributed with its source under compatible terms.

The repository contains no manufacturer ROM, font, manual or disk image.
[NOTICE.md](NOTICE.md) has the references.

## Project history and records

Until 20 November 2026 the modules were called `pega1a_*` and lived in
`rtl/video/`. They were renamed before the first release and there is no
compatibility alias. `verification/rename-20261120.json` links each old file
and hash to the new one.

`ORIGIN.json` and `HISTORY.json` record where each file came from when the
component was extracted from the PC1640 project. Those records, the evidence
and the fidelity reports written before the rename still use the old names
and the placeholder license of that time; that is intentional.

Development happens in a private repository, `palimPEGA1A-dev`. The repository
`palimPEGA1A` receives the versions that are released.
