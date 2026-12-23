# Hardware evidence

Sources: **SM** = KORG SDD-3000 service manual (the 20-page scan; the 21-page scan has the same pages plus one cover). **OM** = the rack unit's owner's manual. SM page numbers are the printed ones, OM page numbers are PDF pages; schematic references are component numbers.

Certainty: **V** = printed in the manual. **R** = read from the schematic scan. **I** = calculated or inferred. **?** = unresolved.

## Used now

| Item | Value | Source | |
|---|---|---|---|
| Sample clock, no modulation | 64 kHz ±2 kHz | SM p.15 | V |
| Clock at full modulation | 40 kHz ±1 to 78 kHz ±2 | SM p.15 | V |
| Delay | 0–1023 ms in 1 ms steps, full bandwidth | SM p.1 | V |
| Memory | "over 65 thousand words" | OM p.18 | V |

## Used in Phase 3: converter and analogue path

| Item | Value | Source | |
|---|---|---|---|
| Converter | AM6012 12-bit DACs with an AM2504 successive-approximation register | KLM-801 IC8, IC9, IC17 | R |
| Range divider | 3.01k / 1.00k, 0.1 % → ÷4.01 | R13/R14, R40/R41 | R |
| Range threshold | 15 V × 4.75/(18.2+4.75) = ±3.10 V | R17/R23, R18/R24 | I |
| Gain into the A/D | 1 + 2k/6.2k = 1.32 | R9/R10 | R |
| A/D span | About ±5.2 V | R3, R5–R8 | I |
| Input gain at LEVEL 5 | −10.3, +3.5, +23.6 dB for +4, −10, −30 dBm | R6–R8, VR101 | I |
| Pre-emphasis | Zero 2.45 kHz, pole 7.2 kHz, about +8.6 dB at 17 kHz | R14–R16, C9, C10 | I |
| De-emphasis | 1.2k, 0.047 µF, 510 Ω; about −9.5 dB at 17 kHz | R91, C42, R97 | I |
| Anti-alias filter, 8th order | 13k/1.5n/1n · 13k/1n/680p · 10k/2.7n/330p · 10k/6.8n/120p | R18–R25, C11–C20 | R |
| Reconstruction filter, 6th order | 13k/1n/680p · 10k/1n/680p · 8.2k/5.6n/220p | R84–R89, C33–C38 | R |
| Op-amps | TL072 on ±15 V | KLM-800, KLM-801 | R |
| Maximum input, LEVEL 5 | −13, +7, +21 dBm | SM p.1 | V |
| Distortion | 0.005 % direct, 0.03 % effect, at 1 kHz | SM p.1 | V |
| Dynamic range | 110 dB direct, 94 dB effect, A-weighted | SM p.1 | V |

**Cross-checks on the readings**

- Multiplying every gain in the effect path (converter drive 2.8, buffer 1.32, range divider 1/4.01, de-emphasis stage 1.13) gives +0.35 dB, almost exactly unity. Those values come from separate parts of two circuit boards, so a misreading in any of them would show.
- The anti-alias values, computed as Sallen-Key stages, give −0.7 dB at 10 kHz, −1.6 dB at 17 kHz and −28 dB at 24 kHz. That fits the published −3 dB at 17 kHz for the whole effect path.
- The three published maximum input levels, multiplied by the three calculated gains, all give about 3.7 V peak. The input resistor readings are therefore consistent.

## Used in Phase 4: feedback and filters

| Item | Value | Source | |
|---|---|---|---|
| LOW cut | 125 / 250 / 500 Hz | SM p.1 | V |
| HIGH cut | 8 / 4 / 2 kHz, −6 dB per octave | SM p.1 | V |
| HIGH cut capacitors | 1.5n / 2.7n / 5.6n across 16k: real corners 6.6 / 3.7 / 1.8 kHz | C45–C47, R92 | R |
| Oscillation | Begins at FEEDBACK of about 7 | OM p.15 | V |
| HOLD | Loops 1.023 s; delay time and feedback are frozen | OM p.7 | V |
| LOW cut slope | **Resolved.** The table prints −3 dB per octave, but C48–C50 form a series ladder with R95 and R96 to ground: first order at 125 Hz, steeper at 250 and 500 Hz. The result matches the published graph | R94–R96, C48–C50, OM p.24 | R |
| Feedback treble network | R12 reads as either 2.2k or 22k. **2.2k is used, provisionally**: with VR1 trimmed so that oscillation starts at 7, it boosts treble by about 8 dB, close to the input pre-emphasis (8.6 dB) that the de-emphasis filter expects. 22k would give only about 3 dB and dull every repeat | R12, C6, VR1 | I |

## Used in Phase 5: modulation

| Item | Value | Source | |
|---|---|---|---|
| Rate | 10 s ±2 s period at 0; 16 Hz ±2 Hz at 10 (published as 0.1–15 Hz) | SM p.14 | V |
| "Triangle" shape | Sharp at the fast-clock end, deliberately rounded at the slow-clock end | SM p.14 fig. 3 | V |
| Control voltage | 2 V to 4 V at full intensity; higher voltage means a faster clock | SM pp.14–15 | V |
| Random | Sampled noise, one new value per cycle, limited by a 5.1 V Zener, then smoothed by C65 through R167 (about 0.33 s with the load) | SM p.14, R167, C65, D17 | V/R |
| Envelope | ×10 rectifier; C62 discharges through R148, 2.2 s. Behind the shaping stage this gives the 4 V to 2.5 V in 2 s of Fig. 4 | SM p.14 fig. 4, R148, C62 | V/R |
| Depth: which manual is right? | See ARCHITECTURE.md section 4 | OM p.8, SM p.15 | ? |

## Worth measuring on a real unit

1. Actual delay at full intensity on the square wave (settles the depth conflict)
2. The frequency balance of the 10th repeat against the 1st (settles R12)
3. Direct and effect gain at each BALANCE number
4. Harmonics at the direct output from +10 to +21 dBm
