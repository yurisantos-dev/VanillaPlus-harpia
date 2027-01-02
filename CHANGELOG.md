# Changelog — Vanilla+ Kernel (harpia)

Format: adapted SemVer `vMAJOR.MINOR.PATCH`.

- **MAJOR:** major base change (e.g. Linux 3.10 → 4.x, GCC → Clang, or a
  compatibility break with older ROMs).
- **MINOR:** new feature or relevant compatible improvement.
- **PATCH:** bug fixes, security/Linux upstream, reverts, or fine-tuning.
- Optional suffixes: `-alphaN`, `-rcN`.

---

## v1.2.1 — 2027-01-01

**Device:** Moto G4 Play (`harpia`)
**Base:** Linux `3.10.108` (MSM8916 / LineageOS 17.1)
**Toolchain:** GCC 4.9.x 20150123 (ARM-EABI, LineageOS 17.1 prebuilts)
**Kernel version:** `3.10.108-Vanilla+-v1.2.1`

### Added

- **TCP Westwood congestion control** (`CONFIG_TCP_CONG_ADVANCED=y`,
  `CONFIG_TCP_CONG_WESTWOOD=y`): Westwood is now the default TCP congestion
  control (`CONFIG_DEFAULT_TCP_CONG="westwood"`). CUBIC remains built in.
- **`blu_active`, `impulse`, and `alucard` CPU governors**
  (`CONFIG_CPU_FREQ_GOV_BLU_ACTIVE=y`, `CONFIG_CPU_FREQ_GOV_IMPULSE=y`,
  `CONFIG_CPU_FREQ_GOV_ALUCARD=y`): available for selection at runtime.
  `performance` remains the compiled-in boot default, and `interactive` is still
  available.

### Notes

- Includes all v1.2.0 features: Maple/SIO/Zen I/O schedulers, CPR voltage offset
  control, AutoSMP, the `hwrng` rate-limit fix, CPU/GPU overclock, Adreno Idler,
  Dynamic Fsync 2.0, the MMC CRC toggle, Boeffla wakelock blocker and force USB
  fast charge.
- The installer reads the installed ROM's `build.prop` and requires **Android 10
  (SDK 29)**. Android 6–9 or 11+ ROMs are cancelled with `INSTALLATION
  CANCELLED` before the boot image is opened; the banner shows the detected ROM,
  the Vanilla+ build and the kernel version.
- Release asset: `VanillaPlus-harpia-v1.2.1.zip` (kernel build `#25`, installer
  build `20270101-210809`, 7,863,235 bytes, SHA-256
  `52b9a9aff33ab3486a0e87fb45b9ba66900176adc7eb5e0ba8afa7f4dd2efa8e`).
- Built and validated offline: zImage, boot image sections, partition SHA-256
  and TWRP zip (`ALL_CHECKS_OK`), plus installer banner/detection fixtures.
  On-device validation of v1.2.1 is pending.

---

## v1.2.0 — 2027-01-01

**Device:** Moto G4 Play (`harpia`)
**Base:** Linux `3.10.108` (MSM8916 / LineageOS 17.1)
**Toolchain:** GCC 4.9.x 20150123 (ARM-EABI, LineageOS 17.1 prebuilts)
**Kernel version:** `3.10.108-Vanilla+-v1.2.0`

### Added

- **Maple, SIO, and Zen I/O schedulers** (`CONFIG_IOSCHED_MAPLE`,
  `CONFIG_IOSCHED_SIO`, `CONFIG_IOSCHED_ZEN`): selectable at runtime through the
  block queue's `scheduler` sysfs attribute or a kernel manager. `noop` remains
  the compiled-in default. Includes Linux 3.10 `elevator_init_fn` fixes so
  switching schedulers does not panic.
- **CPR voltage offset control** (`CONFIG_REGULATOR_CPR`):
  `/sys/kernel/cpr_voltage/voltage_offset_mv` (`0644`) applies an offset from
  -150 to +50 mV to the CPR floor, ceiling and last voltage for every corner;
  `/sys/kernel/cpr_voltage/corners_mv` (`0444`) reports the resulting values.
  All values are clamped to 800–1350 mV; the default offset is 0 mV. Incorrect
  values can cause instability or hardware damage — change one step at a time
  and keep a known-good boot image for rollback.

### Notes

- Includes all v1.1.2 features: AutoSMP CPU hotplug, the `hwrng` rate-limit fix,
  CPU/GPU overclock, Adreno Idler, GPU 100/533 MHz levels, Dynamic Fsync 2.0,
  the MMC CRC toggle, Boeffla wakelock blocker and force USB fast charge.
- The installer reads the installed ROM's `build.prop` and requires **Android 10
  (SDK 29)**. Android 6–9 or 11+ ROMs are cancelled with `INSTALLATION
  CANCELLED` before the boot image is opened; the banner shows the detected ROM
  (e.g. `Havoc-OS 3.11 / Android 10`), the Vanilla+ build and the kernel version.
- Release asset: `VanillaPlus-harpia-v1.2.0.zip` (kernel build `#23`, installer
  build `20270101-121345`, 7,856,993 bytes, SHA-256
  `b58a12df1b9618afc3c05d11f6ac489a838f2fc52868e361365e2167d9bd1caa`).
- Built and validated offline: zImage, boot image sections, partition SHA-256
  and TWRP zip (`ALL_CHECKS_OK`), plus installer banner/detection fixtures.
  On-device validation of v1.2.0 is pending.

---

## v1.1.2 — 2026-12-31

**Device:** Moto G4 Play (`harpia`)
**Base:** Linux `3.10.108` (MSM8916 / LineageOS 17.1)
**Toolchain:** GCC 4.9.x 20150123 (ARM-EABI, LineageOS 17.1 prebuilts)
**Kernel version:** `3.10.108-Vanilla+-v1.1.2`

### Added

- **Dynamic Fsync 2.0** (`CONFIG_DYNAMIC_FSYNC`): defers
  `fsync`/`fdatasync`/`sync_file_range` while the display is active and flushes
  dirty data when the display blanks, on reboot, on panic, or when disabled via
  `/sys/kernel/dyn_fsync/Dyn_fsync_active`. By design, a sudden power loss while
  the screen is on can lose more recently written data.
- **MMC software CRC toggle**: `/sys/module/mmc_core/parameters/use_spi_crc` is
  now writable (`0644`) for kernel managers. MSM8916 uses SDHCI hardware CRC, so
  this only affects SPI-mode hosts.
- **Boeffla wakelock blocker** (`CONFIG_BOEFFLA_WL_BLOCKER`): blocks selected
  wakeup sources listed in
  `/sys/class/misc/boeffla_wakelock_blocker/wakelock_blocker`
  (semicolon- or comma-separated names). The list is empty by default, so no
  wakelock is blocked until configured.
- **Force USB fast charge** (`CONFIG_FORCE_FAST_CHARGE`): when enabled through
  `/sys/kernel/fast_charge/force_fast_charge`, raises USB SDP charging current
  up to 900 mA. Disabled by default.

### Fixed

- Bootloop caused by `interactive` being the compiled-in default CPU governor:
  `cpufreq_governor_interactive` was called during `cpufreq_register_driver()`
  before `cpufreq_interactive_init()` had initialized `gov_lock`, causing a
  NULL pointer dereference in `mutex_lock` at early boot. Reverted the default
  governor to `performance`; `interactive` remains built in and works when
  selected after boot (Havoc-OS sets it at runtime).

### Notes

- Supersedes v1.1.1 (which did not boot due to the default-governor crash);
  includes AutoSMP CPU hotplug, the `hwrng` rate-limit fix, CPU/GPU overclock,
  Adreno Idler and GPU 100/533 MHz power levels.
- AutoSMP is governor-independent. Select `interactive` (recommended) in your
  kernel manager or ROM for the best pairing; the default `performance`
  governor keeps frequencies high and will not trigger core downclocking.
- Validated on hardware (Havoc-OS 3.11, Moto G4 Play XT1603): boots to Android,
  Magisk 30.7 root works, AutoSMP parks CPU1-3 under low load (down to CPU0
  only) and brings them back on load, SmartPack Kernel Manager exposes the
  AutoSMP controls, and the `hwrng` thread dropped from ~100% to ~3-6% of a
  CPU.
- Release asset: `VanillaPlus-harpia-v1.1.2.zip` (kernel build `#19`, installer
  build `20261231-151611`, 7,857,550 bytes, SHA-256
  `44cf0b6793d7c472b12b4c9e4c5cbb643883e4ad0a495925bd19922660080a06`). The
  Dynamic Fsync, `use_spi_crc`, Boeffla wakelock blocker and force fast charge
  additions are included in the release build; the two power features are
  disabled by default.
- The installer reads the installed ROM's `build.prop` and requires **Android 10
  (SDK 29)**. Android 6–9 or 11+ ROMs are cancelled before the boot image is
  opened; the banner shows the detected ROM (e.g. `Havoc-OS 3.11 / Android 10`),
  the Vanilla+ build and the kernel version.

---

## v1.1.1 — 2026-12-31

**Device:** Moto G4 Play (`harpia`)
**Base:** Linux `3.10.108` (MSM8916 / LineageOS 17.1)
**Toolchain:** GCC 4.9.x 20150123 (ARM-EABI, LineageOS 17.1 prebuilts)
**Kernel version:** `3.10.108-Vanilla+-v1.1.1`

### Fixed

- `hwrng` kthread no longer spins at ~100% of a CPU. The MSM pseudo-RNG
  produces data as fast as it is consumed, so `hwrng_fillfn()` looped without
  sleeping, keeping one CPU busy and the `interactive` governor at its maximum
  frequency. This prevented idle CPU frequencies and would stop AutoSMP from
  parking cores. The fill kthread now sleeps 20 ms between entropy batches.

### Notes

- Supersedes v1.1.0; includes AutoSMP CPU hotplug, `interactive` as kernel
  default, and the existing CPU/GPU overclock, Adreno Idler and GPU 100/533 MHz
  power levels.
- Hardware validation of this build is pending.

---

## v1.1.0 — 2026-12-31

**Device:** Moto G4 Play (`harpia`)
**Base:** Linux `3.10.108` (MSM8916 / LineageOS 17.1)
**Toolchain:** GCC 4.9.x 20150123 (ARM-EABI, LineageOS 17.1 prebuilts)
**Kernel version:** `3.10.108-Vanilla+-v1.1.0`

### Added

- AutoSMP CPU hotplug driver (`CONFIG_AUTOSMP`), enabled by default. Idle cores
  are offlined down to `min_cpus` (1) and onlined up to `max_cpus` (4) based on
  CPU load, with a short input boost that keeps two cores online after touch or
  key activity.
- `interactive` CPU governor set as the kernel default, so AutoSMP's
  frequency-based load estimate works out of the box and pairs with the
  already-present interactive governor.

### Changed

- Disabled `msm_performance`'s built-in CPU hotplug
  (`CONFIG_MSM_PERFORMANCE_HOTPLUG_ON=n`) so AutoSMP owns hotplug; the
  `msm_performance` frequency-limit handling is kept, and its CPU hotplug
  notifier is compiled only when `CONFIG_MSM_PERFORMANCE_HOTPLUG_ON` is enabled.
- Kernel identity bumped to `3.10.108-Vanilla+-v1.1.0`.

### Notes

- AutoSMP defaults: `enabled=1`, `min_cpus=1`, `max_cpus=4`, `delay=100 ms`,
  `cpufreq_up=95`, `cpufreq_down=80`, `cycle_up=2`, `cycle_down=2`,
  `cpus_boosted=2`, `min_boost_freq=1026000`, `boost_lock_duration=800 ms`.
- Tunables: `/sys/kernel/autosmp/conf/` and
  `/sys/module/autosmp/parameters/enabled`.
- AutoSMP is governor-independent; no additional governor is required.
  `interactive` is recommended and now the kernel default.
- Hardware validation on the device is pending.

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
