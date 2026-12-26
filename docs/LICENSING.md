# Licensing

Checked 22 December 2026. This is a working record, not legal advice. Re-check it before release.

## What the product contains

| Component | Where | Licence | Closed-source use |
|---|---|---|---|
| `dsp/`, `plugin/`, `tests/` | This repository | Proprietary, written for this project | Yes |
| JUCE 9.0.7 | Downloaded at build time, never copied into the repository | AGPLv3 **or** JUCE commercial terms | Yes, under the JUCE commercial terms only |
| VST3 SDK | Inside JUCE | MIT | Yes; keep the copyright notice |
| AudioUnitSDK | Inside JUCE, macOS only | Apache 2.0 | Yes; keep the notice |
| Barlow typeface, Medium and Bold | `assets/fonts/`, built into the plugin | SIL Open Font License 1.1 | Yes; include `Barlow-OFL.txt`, and do not sell the font by itself |
| HarfBuzz, SheenBidi, libpng, jpeglib, zlib, FLAC, Ogg Vorbis | Inside JUCE | Permissive | Yes; include the notices |

The DSP library has no dependencies. The tests use none either.

## JUCE

The project must **not** be distributed under JUCE's AGPLv3 option. The owner needs a JUCE licence instead:

| Tier | Annual revenue or funding limit | Price per developer |
|---|---|---|
| Starter | $20,000 | Free |
| Indie | $300,000 | $40 a month, or $800 perpetual |
| Pro | None | $175 a month, or $3,500 perpetual |

- Everyone who writes code that depends on JUCE needs a seat. Build and test machines do not.
- For a company, the limit counts all its revenue, not only this product's.
- If a subscription lapses, development and distribution must stop unless matching perpetual seats are bought.
- Do not mix tiers across products.

Terms: https://juce.com/legal/juce-9-licence/ · Prices: https://juce.com/get-juce/

## Rules for this repository

1. **No GPL, LGPL or AGPL code**, and no code copied from open-source plugins.
2. **JUCE stays at 9.0.7 or newer.** Versions up to 8.0.10 bundle an older VST3 SDK that needs a signed Steinberg agreement for closed-source release.
3. **ASIO stays off.** JUCE bundles the ASIO SDK under GPLv3 or a Steinberg proprietary licence. The plugin does not need it; the Windows Standalone uses WASAPI. Sign Steinberg's agreement before enabling `JUCE_ASIO`.
4. **AAX stays off** until Avid's developer agreement is in place.
5. **Do not commit KORG's manuals.** They are KORG's copyright.
6. "VST" is a Steinberg trademark. It is optional to use it, but if it is used, follow Steinberg's guidelines and do not put it in the product name.
