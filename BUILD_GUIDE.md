# Build Guide — Harpia Kernel (Moto G4 Play / MSM8916)

Practical guide for building, modifying, and packaging the **3.10.108** kernel for the **Moto G4 Play (`harpia`)** model **XT1603** on **Android 10** ROMs (LineageOS 17.1 / Havoc-OS 3.11) using **Windows + WSL2 (Ubuntu 22.04)**.

> [!IMPORTANT]
> **Do not use AnyKernel3 / `magiskboot`** to rebuild `boot.img` on this device. The `harpia` bootloader fails to boot images repacked by `magiskboot`. The validated method uses **`mkbootimg.py`** with the real `zImage` + ramdisk + `dt.img`, flashed via `dd` inside the TWRP zip.

---

## 1. Requirements & Environment

- **Host OS:** Linux (or **WSL2 with Ubuntu 22.04** on Windows).
- **Filesystem:** **ext4** (inside WSL, e.g., `~/harpia/...`).
  - **Never build from NTFS (`/mnt/c`, `/mnt/d`)**: NTFS is case-insensitive, rejects Windows reserved filenames (such as `aux.c` in nouveau), and breaks symlinks.
- **Toolchain:** LineageOS `android_prebuilts_gcc_linux-x86_arm_arm-linux-androideabi-4.9` (`lineage-17.1` branch, GCC 4.9.x).
- **Host dependencies (Ubuntu 22.04):**
  - `gcc` (host GCC 11+ requires `HOSTCFLAGS="-fcommon"` to compile the legacy `dtc` in kernel 3.10);
  - `python2` (required by LineageOS 17.1 `mkbootimg.py`);
  - `python-is-python3` (for the GCC 4.9 toolchain wrapper);
  - `make`, `bc`, `bison`, `flex`, `libssl-dev`, `zip`, `unzip`, `git`.
- **Required reference files:**
  - `reference/boot-original.img` — official `boot.img` from the target ROM (e.g., LineageOS 17.1) to extract stock ramdisk, cmdline, and boot parameters.
  - *(Optional)* `reference/boot-magisk.img` — `boot.img` patched by the **Magisk** app, used to automatically preserve root across future kernel builds.

---

## 2. Expected Directory Layout

```text
~/harpia/
├─ android_kernel_motorola_msm8916/   # Kernel source tree (ext4)
├─ reference/
│  ├─ boot-original.img               # Official boot image (stock ramdisk)
│  └─ boot-magisk.img                 # (Optional) Magisk-patched boot image
├─ scripts/
│  ├─ build-harpia.sh                 # Main build + mkbootimg + TWRP zip script
│  ├─ run-build.sh                    # Logging wrapper
│  └─ magisk-survival.sh              # Repack existing kernel with Magisk
└─ out/                               # Build outputs (zImage, dt.img, boot.img, TWRP zip, logs)
```

---

## 3. How to Build

### Option A — From Windows (shortcut)
Double-click `build.cmd` or run in PowerShell:

```powershell
wsl -d Ubuntu2204 -- bash /mnt/d/kernel/scripts/run-build.sh
```

### Option B — Directly inside WSL / Linux
```bash
~/harpia/scripts/build-harpia.sh
```

### What the build script does
1. Applies `harpia_defconfig` (`arch/arm/configs/harpia_defconfig`).
2. Compiles `zImage` (`make -j$(nproc)` with `HOSTCFLAGS="-fcommon"`).
3. Compiles Device Tree blobs (`make dtbs`).
4. Generates `dt.img` with `dtbToolLineage`:
   ```bash
   dtbToolLineage -s 2048 -p <out>/scripts/dtc/ <out>/arch/arm/boot/
   ```
5. Selects the ramdisk source:
   - `reference/boot-magisk.img` if present (`MAGISK_SURVIVAL=auto`, default);
   - otherwise `reference/boot-original.img` (stock ramdisk).
6. Packs `boot.img` with `mkbootimg.py` (Python 2):
   - `--kernel zImage` (the **real** zImage, not double-compressed);
   - `--ramdisk <verbatim extracted ramdisk>`;
   - `--dt dt.img`;
   - `base 0x80000000`, `kernel_offset 0x8000`, `ramdisk_offset 0x01000000`, `tags_offset 0x100`, `pagesize 2048`, `os_version 10.0.0`, `os_patch_level 2022-01`.
7. Verifies that the sections inside `boot.img` match `zImage`, ramdisk, and `dt.img`.
8. Packages the **TWRP flashable zip** containing `boot.img`, SHA-256 checksums, and `META-INF/.../update-binary` (which zeroes the 16 MiB `boot` partition, writes via `dd`, and verifies the final partition SHA-256).
9. Copies the artifacts (`VanillaPlus-harpia-vX.Y.Z-AAAAMMDD.zip`, `boot-harpia-*.img`, `zImage-*`, `dt-*.img`, `build-*.txt`) to `out/`.

> The TWRP zip name follows the Vanilla+ version in `CONFIG_LOCALVERSION` (`VanillaPlus-harpia-vX.Y.Z-AAAAMMDD.zip`); `boot-*`, `zImage-*`, `dt-*` and `build-*` keep the timestamped names.

**Average build time:** ~2m 30s clean; ~30s incremental.

### Useful build flags
| Variable | Purpose |
|---|---|
| `MAGISK_SURVIVAL=auto` | Default: uses `reference/boot-magisk.img` if it exists, otherwise stock. |
| `MAGISK_SURVIVAL=1` | Requires `reference/boot-magisk.img` (fails if missing or invalid). |
| `MAGISK_SURVIVAL=0` | Forces stock ramdisk (builds a boot image **without** Magisk). |
| `MAGISK_BOOT=/path/to.img` | Uses a custom patched `boot.img` as the Magisk reference. |
| `SKIP_COMPILE=1` | Skips compilation and reuses existing `zImage` and `dt.img`. |
| `OUT_SUFFIX=-magisk` | Appends a suffix to generated output filenames. |

### Repack with Magisk without recompiling
```bash
SKIP_COMPILE=1 MAGISK_SURVIVAL=1 OUT_SUFFIX=-magisk ~/harpia/scripts/build-harpia.sh
```
*(On Windows: run `magisk-survival.cmd`.)*

### Clean rebuild
```bash
rm -rf ~/harpia/out/harpia
~/harpia/scripts/build-harpia.sh
```

---

## 4. How to Modify the Kernel

1. **Always edit inside the ext4 clone** (`~/harpia/android_kernel_motorola_msm8916`, or `\\wsl$\Ubuntu2204\home\<user>\harpia\android_kernel_motorola_msm8916` in Windows Explorer).
2. **Where common components live:**
   - **Kernel config (`CONFIG_*` flags):** `arch/arm/configs/harpia_defconfig`
   - **CPU / Regulators / CPR (DTS):**
     - `arch/arm/boot/dts/qcom/msm8916.dtsi` (`qcom,speed0-bin-v1`, `qcom,cpufreq-table`)
     - `arch/arm/boot/dts/qcom/msm8916-regulator.dtsi` (`qcom,cpr-speed-bin-max-corners`)
   - **CPU & GPU clocks:** `drivers/clk/qcom/clock-gcc-8916.c`
     - CPU (`a53sspll`): integer multiples of `19.2 MHz × L` (e.g., L=73 → 1,401.6 MHz; L=83 → 1,593.6 MHz).
     - GPU (`gfx3d_clk_src`): HID divider only (e.g., `GPLL0_AUX/8` → 100 MHz; `GPLL2/2` → 465 MHz; `GPLL0_AUX/1.5` → 533.33 MHz).
   - **GPU power levels & bus vectors (DTS):** `arch/arm/boot/dts/qcom/msm8916-gpu.dtsi` (`qcom,gpu-pwrlevels` and `qcom,gpu-speed-config@2`).
   - **CPU governors:** `drivers/cpufreq/` (`Kconfig`, `Makefile`, `cpufreq_*.c`).
   - **GPU governors / Devfreq:** `drivers/devfreq/` (e.g., `governor_msm_adreno_tz.c`, `adreno_idler.c`).
   - **I/O Schedulers / TCP congestion:** `block/` and `net/ipv4/`.
3. **Save your changes as patches or commits:**
   ```bash
   cd ~/harpia/android_kernel_motorola_msm8916
   git status
   git diff > ~/harpia/out/my-change.patch
   ```
   *(Set `git config --global user.name` and `user.email` before committing.)*
4. **Rebuild** and **always keep a working rollback image** before testing.

---

## 5. Installing & Rolling Back

> [!CAUTION]
> Always take a **TWRP backup of the `boot` partition** before testing a new kernel. The zip modifies **only** the `boot` partition (`system` and `vendor` are untouched).

### Via TWRP (recommended)
```powershell
adb push out\VanillaPlus-harpia-v<version>-<date>.zip /sdcard/
adb shell twrp install /sdcard/VanillaPlus-harpia-v<version>-<date>.zip
adb reboot
```

### Via Fastboot
```powershell
adb reboot bootloader
fastboot flash boot out\boot-harpia-<stamp>.img
fastboot reboot
```

### Rolling back to stock boot
- **TWRP:** Restore → `boot` partition backup; or
- **Fastboot:**
  ```powershell
  fastboot flash boot reference\boot-original.img
  ```

---

## 6. Notes & Common Issues

- **`HOSTCFLAGS="-fcommon"`:** required on modern distros (GCC 10+) to build the legacy `dtc` in kernel 3.10.
- **`CONFIG_MODULES` is disabled:** this kernel does not use `.ko` loadable modules; everything is built-in (`=y`).
- **Extra `+` in `uname -r`:** with `CONFIG_LOCALVERSION_AUTO` disabled, `scripts/setlocalversion` appends `+` when the tree is not at an annotated tag; `build-harpia.sh` exports an empty `LOCALVERSION` to keep the release string exact.
- **AutoSMP hotplug:** enabled by default. Tunables are in `/sys/kernel/autosmp/conf/` (`delay`, `min_cpus`, `max_cpus`, `cpufreq_up`, `cpufreq_down`, `cycle_up`, `cycle_down`, `cpus_boosted`, `min_boost_freq`, `boost_lock_duration`); toggle it with `/sys/module/autosmp/parameters/enabled`. `msm_performance` hotplug is disabled (`CONFIG_MSM_PERFORMANCE_HOTPLUG_ON=n`) so AutoSMP owns CPU hotplug.
- **CPU governors:** `performance` is the compiled-in default, which keeps frequencies high and prevents AutoSMP from parking cores. `interactive`, `ondemand`, `conservative`, `powersave`, `userspace`, `blu_active`, `impulse`, and `alucard` are also built in; select one in your kernel manager or ROM so frequencies scale down at idle. Havoc-OS 3.11 selects `interactive` at runtime, so AutoSMP works out of the box there.
- **Dynamic Fsync:** enabled (`CONFIG_DYNAMIC_FSYNC=y`). Toggle it with `/sys/kernel/dyn_fsync/Dyn_fsync_active` (`1` = defer fsync while the display is active, `0` = stock behavior and flush). Dirty data is also flushed on display blank, reboot, panic, or when disabling.
- **Boeffla wakelock blocker:** write a semicolon- or comma-separated list of wakeup-source names to `/sys/class/misc/boeffla_wakelock_blocker/wakelock_blocker`. The list is empty by default (nothing blocked); `/sys/class/misc/boeffla_wakelock_blocker/version` is read-only.
- **Force fast charge:** disabled by default (`force_fast_charge=0`). Write `1` to `/sys/kernel/fast_charge/force_fast_charge` to raise USB SDP charging current up to 900 mA; use only with a port/charger that can supply it.
- **I/O schedulers:** `maple`, `sio`, and `zen` are built in (`CONFIG_IOSCHED_MAPLE=y`, `CONFIG_IOSCHED_SIO=y`, `CONFIG_IOSCHED_ZEN=y`); `noop` remains the compiled-in default. Select one at runtime via `/sys/block/mmcblk0/queue/scheduler` or a kernel manager.
- **CPR voltage offset:** `/sys/kernel/cpr_voltage/voltage_offset_mv` accepts -150 to +50 mV (default 0); `/sys/kernel/cpr_voltage/corners_mv` is read-only. Offsets are clamped to 800–1350 mV; use small steps and keep a known-good boot image for rollback.
- **TCP congestion control:** Westwood is the default (`CONFIG_DEFAULT_TCP_CONG="westwood"`, `CONFIG_TCP_CONG_WESTWOOD=y`); CUBIC remains built in. Inspect or change it through `/proc/sys/net/ipv4/tcp_congestion_control`.
- **Android 10 only installer:** the release `update-binary` mounts the installed system read-only, reads its `build.prop` and requires Android 10 (SDK 29). Older or newer ROMs abort with `INSTALLATION CANCELLED` before touching the boot image. The banner shows the detected ROM, the Vanilla+ build and the kernel version.
- **Outdated Magisk after an app update:** patch a boot image with the updated Magisk app, replace `reference/boot-magisk.img`, and repack with `SKIP_COMPILE=1`.
- **Havoc-OS 3.11 frequency cap:** `/vendor/etc/init/hw/init.target.rc` may cap `scaling_max_freq` at `1363200` on boot; to use higher frequencies, override `scaling_max_freq` after init (via root/Magisk) and review `thermal-engine.conf`.
- **Do not flash on stock Android 6.0.1:** this guide and its `mkbootimg`/ramdisk parameters are for **Android 10** (`harpia`).
