# Authorship, licenses and references

Copyright (c) 2026 rtzor (Palimbit). Palimbit maintains this component, which
was extracted from the same author's PC1640 FPGA project; earlier private
revisions named the holder as "PC1512 FPGA contributors" or "Palimbit
contributors". It is licensed under GPL-3.0-or-later; the full text is in
LICENSE.

No license had been decided during private development. Until 20 November
2026 the working files carried a placeholder MIT header that the copyright
owner had not chosen; no copy was distributed under it. On that date the owner
set GPL-3.0-or-later, the first and only license this component has been
released under. The placeholder text is not shipped, to avoid confusion; dated
records and evidence that say "MIT" describe those private working files, not
the current terms.

| Files | License | Origin |
| --- | --- | --- |
| `rtl/*.sv` | GPL-3.0-or-later | Original functional implementation |
| `sim/*.cpp` | GPL-3.0-or-later | Authored tests with made-up patterns and glyphs |
| `tools/`, documentation and records | GPL-3.0-or-later | Extraction and maintenance support |

There is no third-party code in this repository. Python, Verilator, compilers
and Make are external tools, not bundled here.

"PEGA1A" and "Paradise" name the original part and its maker and are used only
to say what this component models; "Amstrad PC1640" names the machine it was
written for. This project is not affiliated with or endorsed by Paradise
Systems, Western Digital or Amstrad. No ROM, font, manual or disk image of any
manufacturer is distributed.

## Sources

The model is written from the IBM Enhanced Graphics Adapter technical
reference (Options and Adapters, volume 2), the Amstrad PC1640 Technical
Reference Manual and Paradise documentation of related parts, which the
reports in `docs/` cite; those documents keep their own terms and are not
distributed here.

In addition, MAME (commit `4edb90120a5ec0804a17d6f19ccc588e76b54a06`) was
consulted as a software reference during the first stage, for three points:
Set/Reset disabled in write mode 0, the polarity of the Colour Don't Care
register, and the CRTC indices covered by the timing lock. No MAME code was
copied. Those points have been checked against the documents: the first is
confirmed by the IBM reference and contradicted by the Amstrad manual; the
other two are not confirmed by the documents and remain open. The details are
in `docs/pega1a-first-stage.md`.

## Records

`ORIGIN.json` holds the hashes of the files as they were extracted and
`HISTORY.json` the commits they came from. Later changes are recorded in
`verification/`, and the module and file rename of 20 November 2026 in
`verification/rename-20261120.json`, so that the chain from the original
files to the current ones can be followed.
