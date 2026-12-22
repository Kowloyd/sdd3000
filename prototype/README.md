# Listening prototype

`rackmodel.py` is an offline Python model of the complete unit. It exists to hear and check the design before it is written in C++. It is not part of the plugin.

- **Same as the plugin (Phases 1-3):** preamp, converter, filters, clock. Its effect response matches the C++ engine to 0.01 dB at the tested frequencies.
- **Preview of Phases 4-5:** feedback, HIGH/LOW, INV, HOLD, modulation. The plugin does not have these yet.
- **Estimates in the preview:** the rate knob's law between 0.1 and 16 Hz, the exact rounding of the triangle, linear FEEDBACK and INTENSITY knobs, and a 40 ms blend at the HOLD seam.

`python3 check.py` compares the model with known figures. `python3 make_demo.py <folder>` renders the 18 presets (needs NumPy, SciPy and ffmpeg). `presets.json` lists them; those with a `korg` number are the nine programs of the owner's manual setting chart. All instruments are synthesised, with no third-party samples.
