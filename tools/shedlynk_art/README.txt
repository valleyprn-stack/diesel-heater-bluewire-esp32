SHED MASTER ART TOOLS  -  how the v1.1 screen art was made
==========================================================
Nothing in here goes on the screen or the card. It's kept so more art can be made the same way.

r3d\heater3d_det.js   the 3D heater model (same model as the phone app's 3D view, with more detail:
                      cut-away shell, glow plug, flame, fan, lines). Three.js r158 (three.min.js, MIT).
r3d\harness.html      page that loads the model; the scripts drive it headless in Chrome.
r3d\r3d.py            renders a list of camera/state "shots" to PNG frames (Playwright + Chrome,
                      software GL; each frame is 4 renders averaged for motion blur).
r3d\jobs.py           the shot lists used for v1.1: boot, ignite/shutdown, per-heater clips, spinners.
pack.py               turns frames into the card's .sma files (+ GIF previews). .sma = "SMA1" header,
                      frame offsets, then baseline JPEGs.
ui\ui_art.py          palette, layout and the painted backgrounds.
ui\icons.py           the fan / flame / button icons (drawn at 4x, shrunk).
ui\vlw.py             converts the font to the screen's smooth-font format.
ui\build_headers.py   writes ui_layout.h, ui_fonts.h, ui_icons.h, ui_bgs.h into the firmware folder.
ui\ChakraPetch-*.ttf  the font. SIL Open Font License 1.1, see ui\OFL.txt.

Needs Python 3 with Pillow, numpy and playwright, plus Google Chrome. Easiest: ask Claude to run them.
