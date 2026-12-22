# Authenticity register

What is documented hardware behaviour, and what is ours. Every new behaviour must be added here before its phase closes.

- **VERIFIED**: printed in KORG's service or owner's manual
- **SCHEMATIC**: follows from component values on the circuit diagram
- **ESTIMATE**: our engineering approximation of something KORG did not document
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
| Balance curve: linear, equal parts at 5 | ESTIMATE | The pot and gain values suggest the real curve is slightly different |
| HEADROOM meter zero point | ESTIMATE | Set so that the red LED means clipping; the LED driver reference is unreadable |
| 0 dBFS = +22 dBm | ESTIMATE | Our choice; places +4 dBm at −18 dBFS |
| Delay-time changes crossfade over 8 ms | EXTENSION, always on | The unit jumps |
| Warm Drive | EXTENSION | Our own voicing |
| Clean converter, preamp off, output trim, host bypass | EXTENSION | |

## How the model compares with KORG's published figures

These are test results, printed by every test run.

| Figure | KORG | Model |
|---|---|---|
| Effect dynamic range, A-weighted | 94 dB | 95.1 dB |
| Effect distortion at 1 kHz | 0.03 % typical | about 0.001 % |
| Direct response 20 Hz–20 kHz | ±0.5 dB | within 0.5 dB |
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
