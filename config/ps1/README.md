# PS1 config layout

PS1 disc configuration:

- `SYSTEM.CNF`
- `cd_layout.xml`
- `PADSCRIPT.TXT` for explicitly enabled capture/regression harness runs

The disc boots `ZOOM_000.01`, which DuckStation normalizes to serial
`ZOOM-00001`. The ISO application, volume, and publisher identifiers are
`ZOOMIES`; `mkpsxiso` writes `Zoomies.bin` and `Zoomies.cue` at the repository
root.

`COVER.PNG` is an archival copy of the high-resolution Munchii preview. Native
PS1 BIN/CUE images do not expose cover metadata, so `run-duckstation.sh` also
installs the release copy as `covers/ZOOM-00001.png` when no custom cover exists.

New memory-card blocks use `BAZOOM-00001ZOOMIES`. The PS1 backend still reads
the legacy `BASLUS-00000PSP3` block and changes its directory identity only
after the player explicitly saves successfully. `run-duckstation.sh` likewise
copies legacy per-title/per-serial host card files when the corresponding new
card does not exist, leaving the originals untouched.
