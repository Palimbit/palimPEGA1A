# PEGA1A: registers and planar memory path

2026-10-25. First block of the PC1640 project. Experimental. This report
describes the first stage as it was written in the original PC1640 project; the
validation commands and evidence paths at the end refer to that project and are
kept as a historical record. In this repository, use `tools/run_tests.py`
(see the README).

The stage implements the register front end and the read/write processing on
the four video planes. It is a functional base for the PEGA1A, still without
raster, rendering, PC address map, ROM, PAL or a connected CPU.

## Architecture and scope

- `pega1a_registers.sv` (now `palim_pega1a_registers.sv`): indices and
  registers of the sequencer, graphics controller, attribute controller, CRTC
  and extended controls. Mono/colour bank, switch sense read, protection
  sequence, palette/overscan lock and timing lock.
- `pega1a_planar.sv` (now `palim_pega1a_planar.sv`): four read latches, write
  modes 0/1/2, rotation, Set/Reset, AND/OR/XOR logic, masks and colour compare.
- `pega1a_frontend.sv` (now `palim_pega1a_frontend.sv`): connects both,
  captures the configuration of each request and rejects access modes that were
  not yet implemented.

At this stage the CRTC registers only store the programming for the later
image generator; they do not produce pixels or sync by themselves. The Hercules
and Plantronics controls are stored, but their maps and rendering did not exist
yet. Beam state, IRQ and light-pen address are inputs to the block: their read
paths are tested, not the generation of those events.

VGA write mode 3 is not included: at this stage it is rejected with an error and
memory is not modified.

## Interface contract

Single service clock, tested at 48 MHz. The buses use `valid/ready` for request
and response; an accepted operation has exactly one effect and its response
stays stable until the consumer takes it. Only one memory request can be
outstanding. The I/O front end can be programmed while it is in progress; the
memory operation keeps the parameters it was accepted with.

`plane_offset` is a 16-bit index within each plane. **It is not a physical
PC1640 CPU address.** The mapper added later translates the A0000/B0000/B8000
windows, odd/even and the compatible modes before this level. At this stage
unchained planar access, CPU Display RAM enabled and EGA mode were required;
a request in any other mode is answered with an error and no VRAM transaction.

The VRAM interface exposes 32-bit words: byte 0 belongs to plane 0, byte 1 to
plane 1, and so on up to plane 3. The 65,536 indices represent 256 KiB. The four
byte enables allow planes to be written selectively. No 256 KiB memory and no
SDRAM controller are instantiated in this block. It is a logical contract for a
later adapter.

The backend accepts the command and holds its response until the handshake.
Writes are acknowledged too. A read error does not replace the latches. `reset`
is a cold reset coordinated with that backend, which cancels its outstanding
transactions. External memory is not cleared. Zero values of registers and
latches after reset are a deterministic FPGA policy, not a power-on value
measured on silicon.

On I/O, `claimed` says that the block answers the port. Reads of write-only
registers return FF with `claimed=0`; FF stands for an undriven-bus policy, not
for data guaranteed by the chip. Sequencer index 0 does not implement the IBM
reset, following the Amstrad description.

## Sources and provenance

The model is written from these documents:

- Amstrad PC1640 Technical Reference Manual, section 1, especially 1.11.3
  (IGA control registers and extensions). An HTML transcription is published at
  [seasip.info](https://www.seasip.info/AmstradXT/1640tech/section1.html).
- IBM Personal Computer Technical Reference, Options and Adapters, volume 2,
  Enhanced Graphics Adapter section (pages revised in 1986): latches, rotation,
  logic functions and masks.
- Paradise documentation of related parts (PVC4 data sheet, AutoSwitch EGA user
  manual), cited where a report uses it.

In addition, MAME (commit `4edb90120a5ec0804a17d6f19ccc588e76b54a06`) was
consulted as a software reference, not as evidence about the electronics, for
three points: Set/Reset disabled in write mode 0, the polarity of the Colour
Don't Care register, and the set of CRTC indices protected by the timing lock.
No MAME code was copied into this repository. On 2026-12-19 those three points
were checked against the documents above:

| Point | Implemented behaviour | Documents |
|---|---|---|
| Set/Reset disabled | Write mode 0 writes the rotated CPU data to a plane whose Set/Reset is not enabled; the destination is not kept automatically. | Confirmed by IBM EGA pp. 47 (Enable Set/Reset, revised 20 Jan 1986) and 50 (Mode register, write mode 0). Contradicted by Amstrad TR 1.11.3.20 (Enable Set/Reset: the plane's original contents are preserved) and 1.11.3.19 (Set/Reset applies only where the CPU data bit is 1). Open for PEGA1A. |
| Colour Don't Care polarity | A bit set to 1 makes its plane take part in the colour compare. | Not confirmed. The register prose says the opposite: IBM EGA p. 53 ("don't care ... when this bit is set to 1") and Amstrad TR 1.11.3.26 (setting a bit inhibits the plane). The IBM BIOS parameter table (p. 65) loads 0Fh in the 640-pixel graphics modes and 00h in the text and CGA-compatible modes, which gives a useful compare only with the implemented polarity; that is an inference from the table, not a statement of the document. Open for PEGA1A. |
| CRTC timing lock | Extended Mode Control bit 4 blocks writes to CRTC indices 00h-07h. | Not confirmed. Amstrad TR 1.11.3.1 says bit 4 "prevents modification of the CRT Controller registers which determine sync signal timing" without listing them; read literally that would also include the vertical retrace registers 10h-11h. The IBM EGA has no such lock. Open for PEGA1A. |

## Evidence and provisional decisions

The Amstrad manual contains descriptions that do not match conventional EGA
operation, and the IBM documentation also contradicts itself in places:

| Point | Candidate decision and limit |
|---|---|
| Set/Reset disabled | Passes the rotated CPU data; does not keep the destination automatically. IBM specification (see above). Needs a check on a physical PEGA1A. |
| Mask/ALU | Operate on the latches loaded by an earlier CPU read, even from another address. No implicit read of the destination is added. The Amstrad text describes a hardware read-before-write that needs clarification. |
| Mode 1 | Copies the four latches, subject to Map Mask, without using CPU data, rotation, ALU or Bit Mask (IBM EGA p. 50). |
| Colour Don't Care | Provisionally, a bit set to 1 takes part in the comparison. The Amstrad text and the IBM register paragraph describe the opposite polarity; this is not declared resolved for PEGA1A. A hardware test is needed, and the candidate will be corrected if it contradicts this hypothesis. |
| Odd/even | Sequencer bit 2 set to 1 allows the sequential path according to IBM and its mode table; the Amstrad prose contradicts itself. Odd/even translation was still rejected at this stage. |
| Extended protection | Two consecutive reads of the selected 3B8/3D8 port enable one write to 3BB/3DB; any intervening operation cancels the permission and the write consumes it. The Paradise PVC4 data sheet (p. 4) describes the same strict sequence for its locked registers; for the PEGA1A it still needs a physical test. |
| CRTC lock | Locks indices 0-7 (see above); the Amstrad text does not list the exact set of indices. |
| Status/light pen | Only storage and read-back are verified, not optical phase, coordinates, IRQ or raster of its own. |

The functional test shows that the RTL meets these stated decisions; it does
not turn the hypotheses into observed facts about a physical PEGA1A.

## Validation (original project, 2026-10-25)

These commands belonged to the original PC1640 project; the tools and the
evidence directory are not part of this repository.

```powershell
python tools/run_pega1a.py --output build/pega1a-new-run --verilator-root C:/path/to/verilator/ucrt64
python tools/run_pega1a.py --output build/pega1a-new-negative --verilator-root C:/path/to/verilator/ucrt64 --negative mode1-mask
python tools/measure_pega1a.py --device EP4CE22F17C8 --output build/pega1a-new-fit-e22
python tools/measure_pega1a.py --device EP4CE55F23C8 --output build/pega1a-new-fit-e55
```

The Verilator installation is a development tool chosen by parameter. Each run
used a new directory and kept exact sources, hashes, compiler and logs. The
positive build used `-Wall` without ignoring fatal warnings.

Result of the two-state Verilator bench: **296,108 cases, 3,976,983 checks**,
561,198 memory commands and 2,815,976 service cycles. All 262,144 bytes of the
external model were written and read through the CPU front end. The oracle
computes each bit/pixel independently of the RTL algorithm. The checks cover
I/O decoding, every register value, write modes, latches, masks, compare,
errors, held requests and responses, programming changes during traffic and
coordinated cold reset.

Five compiled negative controls failed for the expected reason: missing unlock,
latch destroyed during a write, Bit Mask wrongly applied to mode 1, inverted
compare polarity and loss of the high address bit. The specific failure was
required, not just any failure.

| FPGA | LE | Registers | Internal RAM / DSP / PLL | Min. setup | Min. hold |
|---|---:|---:|---:|---:|---:|
| EP4CE22F17C8 | 994 | 596 | 0 / 0 / 0 | +9.224 ns | +0.187 ns |
| EP4CE55F23C8 | 991 | 596 | 0 / 0 / 0 | +8.028 ns | +0.185 ns |

The three internal timing models passed on each FPGA, with zero unconstrained
path categories. Synchronous virtual ports were used, with ideal 0 ns external
delays; pins, PHY and board timing are not qualified. Quartus kept warnings for
constant outputs, a clock without a physical location and incomplete board I/O
budgets; they are expected in this virtual study. The 20.833333 ns period is
quantised to 20.833 ns by the tool.

These figures cover **this front end only**. They do not include raster,
external memory, SDRAM, CPU, ROM or OSD, and they say nothing about whether a
complete PC1640 fits. No hardware was programmed.

## Next steps at the time

The next block was the CPU-to-plane mapper, starting with the EGA windows and
odd/even, with address and page tests; then CRTC, sequencer and raster with an
independent pixel oracle. The CGA/MDA/Hercules/Plantronics modes and board
integration were still pending.
