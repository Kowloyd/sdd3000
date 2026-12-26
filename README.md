# RackDelay 64 (working title)

A proprietary, independent recreation of a 1982 rack digital delay. C++17, JUCE 9, VST3 / AU / Standalone.

**Status: Phases 1 to 7 of 9 are done.** The whole signal path of the hardware works, with tempo sync, 50 factory presets and user presets. Still to come: the designed front panel and the final optimisation and validation. Until then the window is a preset bar over a plain list of controls, all of them live.

## Build

You need CMake 3.22 or newer, Git, and a C++17 compiler. The first configure downloads JUCE 9.0.7.

**Mac (Apple Silicon or Intel):** install Xcode and open it once, then `brew install cmake`.

```
git clone https://github.com/Kowloyd/sdd3000.git
cd sdd3000
scripts/build.sh mac -DRACKDELAY_INSTALL_PLUGIN=ON
```

This builds, copies the AU and VST3 into your user plug-in folders, and runs the tests. In Logic, open Settings > Plug-in Manager and rescan; the plug-in is under Audio Units > Independent > RackDelay 64. If it does not appear, run `killall -9 AudioComponentRegistrar` and restart Logic. To check the Audio Unit itself, run `auval -v aufx Rd64 Indp`. For one build that runs on both Mac types, use `mac-universal`.

**Windows 10/11:** install Visual Studio 2022 with "Desktop development with C++".

```
scripts\build.bat
```

Then copy the `.vst3` folder from `build\windows\plugin\RackDelayPlugin_artefacts\Release\VST3` to `C:\Program Files\Common Files\VST3`.

**Linux:** install the packages listed in `.github/workflows/build.yml`, then run `scripts/build.sh linux`.

**DSP library only, no JUCE:** `scripts/build.sh dsp-only`

To use a JUCE checkout you already have, add `-DRACKDELAY_JUCE_PATH=/path/to/JUCE`.

## Before release

- **Licences:** see `docs/LICENSING.md`. A closed-source release needs a JUCE licence; Starter is free up to $20,000 a year.
- **Identity:** set the product name, company, bundle ID and four-character codes in `CMakeLists.txt` and `plugin/CMakeLists.txt`. Hosts use them to recognise saved sessions, so do not change them after release.
- **Trademarks:** KORG and SDD-3000 are KORG's names. They are used in `docs/` only to identify the reference hardware.
- **Signing:** macOS distribution needs signing and notarisation.

## Documents

- `docs/ARCHITECTURE.md`: structure, signal flow, assumptions, plan
- `docs/AUTHENTICITY.md`: what is documented hardware and what is our approximation or extension
- `docs/LICENSING.md`: third-party components and rules
- `docs/HARDWARE_EVIDENCE.md`: every hardware value, its source, and how certain it is
