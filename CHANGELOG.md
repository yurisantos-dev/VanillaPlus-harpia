# Changelog — Vanilla+ Kernel (harpia)

Format: adapted SemVer `vMAJOR.MINOR.PATCH`.

- **MAJOR:** major base change (e.g. Linux 3.10 → 4.x, GCC → Clang, or a
  compatibility break with older ROMs).
- **MINOR:** new feature or relevant compatible improvement.
- **PATCH:** bug fixes, security/Linux upstream, reverts, or fine-tuning.
- Optional suffixes: `-alphaN`, `-rcN`.

---

## v1.0.0 — 2026-12-31

**Device:** Moto G4 Play (`harpia`)
**Base:** Linux `3.10.108` (MSM8916 / LineageOS 17.1)
**Toolchain:** GCC 4.9.x 20150123 (ARM-EABI, LineageOS 17.1 prebuilts)
**Kernel version:** `3.10.108-Vanilla+-v1.0.0`

### Added

- CPU overclock: 1.4 GHz and 1.59 GHz (1401.6 MHz and 1593.6 MHz) with MSM8916
  CPR speed-bin 0 support.
- GPU overclock up to 533 MHz (533.33 MHz, GPLL0_AUX / 1.5).
- 100 MHz GPU power-saving level.
- Adreno Idler 1.1 (arter97) adapted to `msm-adreno-tz`; the GPU idles at
  100 MHz.
- Vanilla+ kernel identity and versioning (`3.10.108-Vanilla+-v1.0.0`).

### Changed

- GPU power levels and bus votes updated: six levels in both GPU profiles
  (533.33 / 465 / 310 / 200 / 100 / 19.2 MHz).
- `VDD_DIG` fmax raised to 533.33 MHz; initial GPU level set to 310 MHz.

### Fixed

- GPU speed-bin 2 fmax and frequency table updated to match the new 533.33 MHz
  top level.

### Notes

- 560 MHz exactly is not available on this MSM8916: the `gfx3d` RCG is
  HID-only (no MND) and the PLLs are 800 / 884.736 / 930 MHz. 533.33 MHz is
  the real clock closest to 560 MHz.
- 465 MHz and 533.33 MHz share the same `VDD_DIG` HIGH rail.
- Tested on Havoc-OS 3.11 (Android 10, `QQ3A.200805.001`).
- Idle: 100 MHz; WebGL load: 533.33 MHz.
