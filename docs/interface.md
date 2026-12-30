# Native IGA integration contract

`palim_pega1a_iga` exposes a synchronous ready/valid CPU byte port, a register I/O
port, two external memory clients, RGB and native raster/status outputs. See
the declaration in `rtl/palim_pega1a_iga.sv` for signal widths.

- `clk` is the service clock; the raster dividers produce the PC1640 dot rates
  from 48 MHz. Changing that clock alone does not preserve raster frequencies.
- `reset` invalidates internal state. For FONT_CACHE=1 allow the 256-entry
  metadata clear to finish; memory backpressure remains part of the handshake.
- CPU address decoding/planar mapping lives inside the component. The external
  VRAM port is 65536 words of 32 bits, one byte per plane; `vram_be` selects
  planes. The 128 KiB CPU aperture is not the backing-store size.
- Hold requests until ready and responses until consumed. At most one request
  per exposed memory client may be outstanding. A memory arbiter must preserve
  the correspondence and order of its responses; it must not cancel accepted
  replies on an unrelated reset. Scan latency affects renderer deadlines.
- Keep the two memory clients in order. A scan read must return every byte
  written by VRAM writes accepted (`vram_valid && vram_ready`) before that scan
  read was accepted (`scan_valid && scan_ready`). One controller that runs one
  accepted command at a time does this by itself; a posted-write queue on the
  VRAM port needs a forwarding path or a drain before scan reads. With
  FONT_CACHE=1 a refill replaces both font planes of its row with the scan
  reply, so an older reply would undo a write the cache already holds. The
  cache accepts no CPU write from the lookup of a refill until its reply is
  stored, so order of acceptance is enough.
- A line holds at most 256 cells, the most CRTC 01h can display. Horizontal
  panning of a 256-cell line shows no 257th cell.
- In nine-dot EGA text register 13h follows the order of the Technical
  Reference: 8 is no shift, 0 to 7 shift one to eight dots.
- Supply the same backing store to CPU VRAM and scan access. FONT_CACHE=0 uses
  an internal font shadow. FONT_CACHE=1 coherently mirrors accepted plane writes
  and refills font rows through the scan client. Neither profile embeds a font.
- `lightpen` and `lightpen_button_n` must be synchronous to `clk`. The component
  has no synchronizer for them: a rising edge of `lightpen` latches the beam
  address and `lightpen_button_n` is read directly as a status bit. A host that
  wires a real pen must pass both through a two-flip-flop synchronizer and hold
  `lightpen` for at least one `clk` cycle. A host without one ties `lightpen` to
  0 and `lightpen_button_n` to 1.
- `switches_on`, enable, light-pen inputs and IRQ routing are supplied by the
  host. The PC1640's motherboard switch latch and interrupt controller are not
  part of this IP.
- RGB, sync, beam position and active area describe the native IGA raster.
  VGA/SCART scalers, frame buffers, OSD, output PLLs and board pins belong outside
  this component. Converting presentation must not replace native status timing.

Tests cover planar addressing/ALU/latches, documented register behavior, text
and raster contracts, banked glyph selection and both font storage profiles.
Undocumented extensions, PAL/DRAM/analog timing and complete real-chip behavior
remain unqualified. The retained reports separate documented facts, implemented
contracts and hardware hypotheses. The component is not a fully verified
replacement for the chip.
