# Architecture and development plan

## 1. Source tree

There are no empty stubs.

```
RackDelay/
├── CMakeLists.txt, CMakePresets.json
├── cmake/Juce.cmake              pinned JUCE 9.0.7, or a local checkout
├── dsp/                          C++17 library, no JUCE, no platform code
│   ├── include/rackdelay/
│   │   ├── HardwareReference.h   documented hardware constants
│   │   ├── SincKernel.h          shared resampling kernel
│   │   ├── ClockDomainBridge.h   host rate <-> hardware memory clock
│   │   ├── DelayMemory.h         64K-word memory, click-free time changes, HOLD
│   │   ├── LinearSmoother.h
│   │   ├── DelayEngine.h         the complete unit, one or two channels
│   │   ├── ClockCalibration.h    modulation range, provisional, in one place
│   │   ├── AnalogInputStage.h    preamp: Original Preamp, Warm Drive
│   │   ├── AnalogFilters.h       emphasis, anti-alias, reconstruction, HIGH/LOW and feedback network
│   │   ├── VintageConverter.h    12-bit converter with range switch
│   │   ├── AnalogOutputStage.h   output amplifier
│   │   ├── OversampledShaper.h   low-alias clipping
│   │   ├── ModulationEngine.h    LFO, random, envelope follower, shaping
│   │   ├── StereoRouter.h        output modes as sets of smoothed gains
│   │   └── TempoSync.h           note lengths, tap tempo
│   └── src/
├── plugin/                       thin JUCE wrapper: parameters, buses, state
│   ├── PresetManager.*           factory bank, user presets, files
│   ├── PluginEditor.*            the window: scales the panel, remembers its size
│   └── gui/                      no DSP code; talks to parameters and a few meters only
│       ├── FrontPanel.*          layout and behaviour of the whole front
│       ├── Controls.*            knob, slide switch, button, key row, value field
│       ├── Displays.*            seven-segment window, headroom meter
│       ├── PresetBar.*           preset browser and Save
│       └── Theme.*               colours, lettering, menus and dialogs
├── assets/fonts/                 Barlow, built into the plugin
├── tests/
│   ├── DspTests.cpp              timing, stability, real-time safety
│   ├── RegenerationTests.cpp     feedback, HIGH/LOW, INV, HOLD
│   ├── ModulationTests.cpp       LFO, random, envelope, stereo clock
│   ├── OutputTests.cpp           output modes, tempo sync, tap tempo
│   ├── HardwareTests.cpp         model against KORG's published figures
│   ├── PresetTests.cpp           factory bank, files, session state
│   ├── PanelTests.cpp            every control, layout, window size
│   └── PluginHostTest.cpp        loads the built VST3 as a host would
├── presets/factory.json          the 50 factory presets, built into the plugin
├── demo/                         listening demo rendered with the plugin's DSP
├── tools/OfflineRender.cpp       command-line renderer
├── scripts/                      build.sh, build.bat
├── .github/workflows/build.yml   macOS universal, Windows, Linux
└── docs/
```

## 2. Signal flow

This follows the service manual's block diagram. It differs from the brief's section 2 in a few places; see section 4.

```
 IN ─► input attenuator ─► preamp (LEVEL) ─┬──────────────────────► DIRECT ───────────┐
                                           │                                          │
                                           ▼                                          │
      ┌───────── feedback ◄─ INV ───────► (+)                                         │
      │                                    ▼                                          │
      │                             pre-emphasis ─► headroom meter                    │
      │                                    ▼                                          │
      │                             8th-order low-pass ─► bypass mute                 │
 ┌────┼──────────── hardware clock domain, 64 kHz (40–78 kHz swept) ────┐             │
 │    │  sample/hold ─► range switch ─► 12-bit A/D ─► 64K-word MEMORY   │             │
 │    │  sample/hold ◄─ range switch ◄─ 12-bit D/A ◄──────────┘         │             │
 └────┼─────────────────────────────────────────────────────────────────┘             │
      │                                    ▼                                          │
      │                    6th-order low-pass ─► de-emphasis ─► HIGH ─► LOW           │
      │                                    ▼                                          │
      └────────── FEEDBACK level ◄─────────┴──► EFFECT ─► output INV ─► (+) ◄─────────┘
                                                                         ▼
                                              output amp ─► +MIX, −MIX, DIRECT outputs

 Clock control:  triangle / square / random / envelope ─► INTENSITY ─► VCO ─► memory clock
```

Built so far: everything except the DELAY MOD control input.

## 3. The main design decision: work in the hardware's clock domain

Most delay plugins keep a buffer at the DAW's sample rate and move a read pointer. The original does something different. Its delay is a fixed number of memory words, and modulation changes the *clock* that moves them. `ClockDomainBridge` runs the memory at the original's clock, whatever the session rate is.

- **Modulation behaves like the hardware.** Sweeping the clock bends audio that is already in memory. A square wave gives a pitch interval that lasts until the memory has been re-clocked. That is the original "trill" effect.
- **The converter runs at the right rate.** Quantisation noise will be spread over the original's spectrum, not the session's, so 44.1 and 192 kHz sessions should match.
- **Feedback can close inside the clock domain,** so short flanging loops need no added resampler delay.

The cost is a fixed latency of about 2.3 ms (109 samples at 48 kHz), including the oversampled clipping stages. It is reported to the host, which compensates. When monitoring live through the plugin, that latency applies to the direct sound too.

## 4. Where the manuals and the brief differ

| Topic | Brief | Service / owner's manual | Plan |
|---|---|---|---|
| "13-bit" | 12 bits plus an extra bit | The extra bit is a **range switch**. Loud samples are divided by 4.01 before a 12-bit converter and restored after it | Model the range switch. Fine steps when quiet, coarser when loud |
| Emphasis | Not mentioned | Treble is boosted about 9 dB before conversion and cut after | Include it; it shapes noise and high-frequency headroom |
| LOW / HIGH filters | Inside the feedback loop, frequencies unknown | 125/250/500 Hz and 8/4/2 kHz, in the **whole delayed path** | Follow the hardware: the first echo is filtered once, and each repeat again |
| Preamp | Progressive soft saturation | TL072 op-amps, 0.005 % distortion, then hard clipping | **Decided:** Original Preamp follows the schematic and is the default. Warm Drive is a separate extension |
| Polarity | One INV control | **Two**: one in the feedback loop, one at the output | Provide both |
| +/− MIX stereo | Must stay mono-compatible | The owner's manual warns that the effect cancels in mono | **Done:** provided as on the hardware. Stereo, Mono and Direct / +Mix all survive in mono; +Mix / −Mix cannot, by its nature |
| HOLD | Freeze current memory | Always loops the full 1023 ms | Follow the hardware |
| Modulation depth | Not specified | The two manuals **conflict**; see below | **Decided:** service manual range, provisional, set in `ClockCalibration`  |

**Modulation conflict.** The owner's manual says modulation only ever shortens the delay, down to half the displayed time. The service manual calibrates the clock at 64 kHz with no modulation, sweeping 40 to 78 kHz at full intensity. That means 1.60× to 0.82× the displayed time. Both span about 2:1. The service manual gives factory measurement limits, so it takes priority. A measurement on a real unit would settle it.

### Output modes and timing

| Output mode | Left | Right | In mono |
|---|---|---|---|
| Stereo (default) | left path, +MIX | right path, +MIX | Effect stays |
| Mono | +MIX | +MIX | Effect stays |
| Direct / +Mix | DIRECT | +MIX | Effect stays. At BALANCE 10: direct left, effect right |
| +Mix / −Mix | +MIX | −MIX | Effect disappears; the direct sound stays |

- The last three are the hardware's own connections. The hardware is mono, so a stereo track is summed to mono for them.
- A mono track always gets +MIX, whatever the mode.
- In sync, a note longer than 1023 ms is halved until it fits. The memory has the original's size, and a halved note stays in time.
- Sync sets DELAY TIME only. HOLD still loops 1023 ms, as on the hardware, and modulation still moves the delay around the synced value.

### Presets

- **Factory bank:** 50 presets in `presets/factory.json`, compiled into the plugin. They cannot be overwritten or lost. The first nine are the owner's manual's setting chart.
- **User presets:** one `.rackpreset` file each, in plain JSON with choices stored as text. The same file works on macOS and Windows.
  - macOS: `~/Library/Audio/Presets/Independent/RackDelay 64/`
  - Windows: `%APPDATA%\Independent\RackDelay 64\Presets\`
- **Not stored in a preset:** Bypass, TAP and the tapped tempo. They belong to the session.
- **Other versions:** controls a file does not mention get their default. Unknown entries are ignored.
- **Levels:** each factory preset's Output Trim was set by measurement, so that switching presets does not jump in loudness.
- **Audio Unit:** the factory bank also appears as the host's own preset list. VST3 uses only the plugin's browser, because a program list there would add an automatable parameter.

## 5. Technical assumptions

The full list, with the class of each behaviour, is in AUTHENTICITY.md.

| Assumption | Status |
|---|---|
| 64 kHz nominal clock, 64 words per millisecond, 65,536 words | Verified in the manuals |
| Changing delay time crossfades over 8 ms | Our choice: the brief asks for no clicks |
| Balance is linear, 50/50 at centre | From the brief; the hardware curve has not been measured |
| Bypass mutes the memory input and passes only the direct signal, still through the preamp | Verified in the manuals |
| Resampling between host and clock is transparent (flat to 17 kHz, residue about −100 dB) | Measured by the tests |
| Unit-to-unit tolerance (clock ±2 kHz) is not modelled | Our choice |

The Pedal owner's manual supplied with the project was not used.

## 6. Plan

| Phase | Content | Gate before moving on |
|---|---|---|
| 1 ✔ | Structure, CMake, JUCE, independent core | Builds; the VST3 loads in a host |
| 2 ✔ | Delay engine | Exact timing at six sample rates; no clicks, NaN or allocation |
| 3 ✔ | Range-switched converter, emphasis, both low-pass filters, input and output stages, headroom meter | Published figures: 94 dB range, 0.03 % distortion, −3 dB at 17 kHz, clip levels |
| 4 ✔ | Feedback, HIGH/LOW filters, both INV switches, HOLD | Oscillation starts at about 7; filter curves match the published graph; bounded at 10 |
| 5 ✔ | Four waveforms, intensity, rate | 0.1–16 Hz; 40/78 kHz limits; envelope decay matches the service figure |
| 6 ✔ | Stereo modes, tempo sync, tap | Routing and mono-sum tests; sync above 1023 ms handled explicitly |
| 7 ✔ | Presets and 50 factory programs | Start from the nine programs in the owner's manual; round-trip tests |
| 8 ✔ | Front panel | Readable at several scales. An original design in 1980s rack style, without KORG's name, logo or copied artwork |
| 9 | Optimisation, soak tests, full validation | pluginval and auval; Logic and Windows host checks |
