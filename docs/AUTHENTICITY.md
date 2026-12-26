# Authenticity register

What is documented hardware behaviour, and what is ours. Every new behaviour must be added here before its phase closes.

- **VERIFIED**: printed in KORG's service or owner's manual
- **SCHEMATIC**: follows from component values on the circuit diagram
- **ESTIMATE**: our engineering approximation of something KORG did not document
- **DERIVED**: calculated from the two above
- **EXTENSION**: not in the original; optional, and off by default

No behaviour has been compared with a real unit yet. "Verified" means verified against KORG's documents.

## Implemented

| Behaviour | Class | Basis |
|---|---|---|
| 0–1023 ms in 1 ms steps, 65,536-word memory, 64 kHz clock | VERIFIED | SM p.1, p.15; OM p.18 |
| Changing the clock bends audio already in memory | SCHEMATIC | Block diagram: the VCO drives the converter and memory |
| Input gain: LEVEL pot over range resistor, three ranges | SCHEMATIC | R6–R8, VR101 |
| Input is clean, then clips hard | SCHEMATIC | TL072 stages with no saturating element. SM p.1 gives 0.005 % direct distortion |
| Maximum input −13 / +7 / +21 dBm at LEVEL 5 | VERIFIED | SM p.1; the model lands within 0.4 dB |
| 10 Hz bass corner on the −30 range | SCHEMATIC | C3 with R6 |
| Exact clip voltage inside the unit | ESTIMATE | Only the output maximum is printed; the internal stages are assumed equal |
| Pre-emphasis and de-emphasis | SCHEMATIC | R14–R16, C9, C10; R91–R97, C42 |
| 8th-order and 6th-order low-pass filters | SCHEMATIC | R18–R25, C11–C20; R84–R89, C33–C38 |
| 12-bit converter with a 4.01:1 range switch at ±3.10 V | SCHEMATIC | R13–R24, IC8, IC9, IC17 |
| Clipping before the sampler folds back, as in the unit | SCHEMATIC | No filter between IC4-2 and the sample-and-hold |
| Converter linearity errors, analogue hiss | ESTIMATE | Not modelled: the converters are ideal and the circuit is noiseless |
| BYPASS mutes the memory input but keeps the preamp | VERIFIED | Block diagram; OM p.9 |
| Output attenuator +4 / −10 / −20 dBm | VERIFIED | SM p.1 |
| HIGH and LOW act on the whole delayed path, so on the first repeat too | VERIFIED | OM p.7; IC15-2 |
| LOW 125 / 250 / 500 Hz | SCHEMATIC | Ladder C50, C49, C48 with R95, R96. −3 dB at 112, 237 and 541 Hz; the slope steepens with each setting |
| HIGH 8 / 4 / 2 kHz | SCHEMATIC | C47, C46, C45 across R92. The real corners are 6.6, 3.7 and 1.8 kHz; they match the published graph at 17 kHz within 0.5 dB |
| Feedback closes inside the clock domain, with its own emphasis network | SCHEMATIC | R12, R13, C6, C8, VR1 into IC2-1 |
| R12 = 2.2k | ESTIMATE | Print reads as 2.2k or 22k. 2.2k mirrors the input pre-emphasis |
| Oscillation from about FEEDBACK 7 | VERIFIED | OM p.15. Trimmer VR1 is set to give it; the model measures 6.97 |
| FEEDBACK knob is linear | ESTIMATE | The CPU's table is not documented |
| Bass coupling capacitors in the delayed path | SCHEMATIC / ESTIMATE | C39 and C8 calculated; the load on C44 is estimated |
| Loop INV affects repeats only; output INV affects the mix only | VERIFIED | OM pp.7, 9 |
| HOLD loops the last 1.023 s with no degradation, freezes delay time and feedback, and ignores new input | VERIFIED | OM p.7 |
| HOLD press, seam and release blended over 8 ms | EXTENSION, always on | The unit switches at once and can click |
| Four sources (triangle, square, random, envelope) sweep one memory clock | VERIFIED | OM p.8, SM p.14 |
| Triangle has a sharp top and rounded bottom | VERIFIED | SM p.14, Fig. 3 |
| Shaping law: source to the power 1.6, shared by all four sources | ESTIMATE | Fitted to two KORG drawings: Fig. 3 gives 1.6–1.7, Fig. 4 about 1.5 |
| LFO: 10 s per cycle at 0, 16 Hz at 10 | VERIFIED | SM p.14 |
| FREQUENCY knob is exponential between those ends | ESTIMATE | The CPU's table is not documented |
| INTENSITY scales the sweep linearly around 64 kHz | ESTIMATE | Only 0 and 10 are documented. The circuit may bend the values between |
| Envelope: ×10 half-wave rectifier, 1 ms attack, 2.2 s release | SCHEMATIC | R148–R150, R166, R210, C61, C62 |
| At rest, the envelope at INTENSITY 10 holds the delay at 1.6× the display | DERIVED | 2 V at rest is 40 kHz (SM pp.14–15). Provisional, like the range itself |
| Random: new value per cycle, smoothed over about 0.33 s | SCHEMATIC | R167, C65 and the input load |
| Random values evenly spread | ESTIMATE | The noise level is not documented |
| Random sequence restarts on reset, so renders repeat | EXTENSION, always on | The unit's noise is truly random |
| In stereo, one clock for both channels; the envelope follows the louder one | EXTENSION | The original is mono |
| DIRECT, +MIX and −MIX outputs; output INV acts on +MIX only | VERIFIED | Owner's manual, Output Section |
| Direct / +Mix and +Mix / −Mix modes | VERIFIED | The manual's stereo "A" and "B" connections |
| All three outputs at the same level | ESTIMATE | The summing resistors differ slightly between outputs |
| Stereo mode with two separate paths; stereo tracks summed to mono in the other modes | EXTENSION | The original is mono |
| Host tempo sync and tap tempo | EXTENSION | Off by default; the default is the original's milliseconds |
| Balance curve: linear, equal parts at 5 | ESTIMATE | The pot and gain values suggest the real curve is slightly different |
| HEADROOM meter zero point | ESTIMATE | Set so that the red LED means clipping; the LED driver reference is unreadable |
| 0 dBFS = +22 dBm | ESTIMATE | Our choice; places +4 dBm at −18 dBFS |
| Delay-time changes crossfade over 8 ms | EXTENSION, always on | The unit jumps |
| Warm Drive | EXTENSION | Our own voicing |
| Front panel | EXTENSION | Section order and control names follow the hardware. The drawing, colours and lettering are our own. Additions are on the separate "Plugin options" strip. The dot after the program number and the two-digit program number are ours too |
| Clean converter, preamp off, output trim, host bypass | EXTENSION | |

## How the model compares with KORG's published figures

These are test results, printed by every test run.

| Figure | KORG | Model |
|---|---|---|
| Effect dynamic range, A-weighted | 94 dB | 95.1 dB |
| Effect distortion at 1 kHz | 0.03 % typical | about 0.001 % |
| Direct response 20 Hz–20 kHz | ±0.5 dB | within 0.5 dB |
| LOW 125 / 250 / 500 at 20 Hz, from the graph | about −16 / −22 / −32 dB | −15.1 / −21.9 / −31.7 dB |
| HIGH 8k / 4k / 2k at 17 kHz, from the graph | about −13 / −17.5 / −23 dB | −12.6 / −17.2 / −23.4 dB |
| Start of oscillation | FEEDBACK about 7 | 6.97 |
| Clock at INTENSITY 10 | 40 / 78 kHz | 40 / 78 kHz |
| Envelope after a 100 ms burst, then 2 s later | about 4 V, 2.5 V | 3.84 V, 2.43 V |
| Effect response at 17 kHz | −3 dB | **−3.8 dB** (re 1 kHz) |

Two gaps are left visible on purpose:

- **Distortion is lower than the real unit's**, because converter errors are not documented and so are not modelled.
- **The top octave is 0.8 dB below the specification** at 17 kHz. That is what the schematic's values give. It has not been adjusted to match.

At the slowest clock (40 kHz) the digital filters differ from the calculated circuit by up to 1.6 dB at 17 kHz. At 52 kHz and above they stay within 0.5 dB.

## Provisional: modulation depth

| Source | Range at full intensity |
|---|---|
| Service manual calibration, SM p.15 (**in use**) | 0.82× to 1.6× the displayed time |
| Owner's manual, OM p.8 | 0.5× to 1× |

The whole range is held in one object, `dsp/include/rackdelay/ClockCalibration.h`. Latency, buffers and filter tables follow from it. A test runs the engine with the owner's manual range to prove that the swap needs no other change.

## Measurements to take when a real unit is available

1. Clock frequency or delay at intensity 0, 5 and 10 on the square wave → `ClockCalibration`
2. Harmonics at the DIRECT output from +10 to +24 dBm → clip voltage
3. Level of each output at BALANCE 0, 2.5, 5, 7.5 and 10 → balance curve
4. Idle noise and distortion of the effect output → converter errors
5. Frequency balance of the 10th repeat against the 1st → feedback network
