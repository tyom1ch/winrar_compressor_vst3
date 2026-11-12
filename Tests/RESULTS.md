# Verification — 1.0.0

## Done

- All plugin sources (`PluginProcessor`, `PresetManager`, `XpLookAndFeel`, `XpWidgets`,
  `XpDialogs`, `PluginEditor`) pass a clang C++20 syntax check against JUCE 8.0.15 headers
  with `-Wall -Wextra -Wshadow`.
- GitHub Actions run 43209082717 (first commit): `build-windows` (MSVC x64, VST3 + Standalone)
  succeeded, `dsp-tests` (Ubuntu) passed 2/2.
- The Windows Standalone artifact was launched on Windows 10 at 125% DPI. The editor opens at
  UI scale 125%, the trial nag dialog appears and the layout matches the reference mockup.

## dsp_checks

- Static curve: hard/soft knee, ∞:1, auto make-up.
- Ballistics: 10 ms attack and 100 ms release time constants, RMS sine reading, steady reduction.
- Transparency: unity settings give a bit-exact delay by the reported latency (mono and stereo).
- Methods: every method is bit-exact without gain reduction. "Максимальный" differs under reduction.
- Corrupted archive: 0% gives zero events and `recovery` has no effect. 100% gives glitches that
  are deterministic and independent of block size. No NaN.
- Limiter: never exceeds −0.3 dBFS.
- Blocks: outputs for block sizes 1/64/511/512/1000/4096 match; latency does not depend on options.
- Extremes: silence stays silent; +18 dB hot input stays finite and ≤ 0 dBFS.

## layout_checks

- 100% = 804×489, 200% = 1608×978; scale round trip for every menu scale.
- 805 window widths with no overflow; letterboxing for hosts that force a wide window.
- All controls inside the design area; fader hit regions and toolbar buttons do not overlap.

## Not checked here

- Mouse interaction inside a DAW (FL Studio / Reaper / Ableton): open the plugin and try
  100→200→100% resizing (menu and corner drag), project save/reload, automation, factory and
  user presets, bypass, compression methods on drums, corruption at 0/50/100%, and the nag toggle.
