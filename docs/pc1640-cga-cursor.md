# PC1640 CGA and text cursor integration

Promotes the three existing PC1640 derivatives: graphics/text selection from
attribute mode in EGA, text-page gating only for text, CRTC17 row addressing
for odd/even and byte CGA layouts, and the existing EGA end-zero cursor rule.
Ports, modes, planar operations, VRAM size and scan timing remain unchanged.
The font-cache area experiment is not included. ORIGIN/HISTORY are
unchanged; additive provenance is in
verification/pc1640-cga-cursor-20261113.json.

The project-authored native regression is recovered from the PC1640 custody
record, with its asset/member hashes. It exercises real CPU writes and byte
readback using captured mode4/mode6 register values and generated patterns;
it contains no manufacturer BIOS or font payload. The renderer test adds an
independent cursor oracle across rows, enable/phase and EGA/legacy modes.
Negative controls restore each demonstrated graphics/cursor error. Simulation
does not certify new physical VGA/SCART or a complete PEGA silicon model.
