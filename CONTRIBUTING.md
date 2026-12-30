# Contributing to palimPEGA1A

The controller does not depend on any machine, CPU or board, and a change has
to leave it that way.

After a change of logic, run the suites it affects and at least one negative
control, which breaks the design on purpose to check that the tests notice.
The README has the commands under [Testing](README.md#testing).

Every file keeps its licence and its authorship, and the origin and the hashes
recorded in `ORIGIN.json`, `HISTORY.json` and `verification/` are preserved.
RTL, tests and tools are GPL-3.0-or-later. No 80286 core has been used as a
source or as a reference. BIOS images, adapter ROMs, fonts, disks,
manuals and reference executables from elsewhere stay out of the repository.

When you describe a result, keep simulation, fit and timing, and tests on a
physical board apart.
