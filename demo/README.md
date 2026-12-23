# Listening demo

`make_demo.py` renders 18 presets through the plugin's own DSP, using the small `OfflineRender` tool that is built with the tests:

```
scripts/build.sh dsp-only
python3 demo/make_demo.py out build/dsp-only/tests/OfflineRender
```

It needs NumPy, SciPy and ffmpeg. `presets.json` lists the settings. Those with a `korg` number are the nine programs in the owner's manual's setting chart. All instruments are synthesised in `instruments.py`; there are no third-party samples.

The wide presets use the unit's +MIX and -MIX outputs, made here in two passes. The plugin gets those outputs in Phase 6.
