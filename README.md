# Vanilla+ Kernel — Moto G4 Play (harpia)

Vanilla+ is a custom kernel for the **Moto G4 Play (`harpia`)** based on the
LineageOS MSM8916 Linux 3.10.108 kernel.

## Features

- CPU overclocked up to **1593 MHz**
- Adreno GPU overclocked up to **533 MHz**
- **100 MHz** GPU power-saving level
- **Adreno Idler** available
- **AutoSMP** CPU hotplug (CPU cores scale between 1 and 4 based on load)
<<<<<<< HEAD
- **`interactive`** CPU governor is recommended for AutoSMP.
- **Dynamic Fsync 2.0** 
- **MMC Software CRC toggle**
- **Boeffla wakelock blocker** empty by default
- **Force USB fast charge** 900 mA on USB SDP.
=======
- **`interactive`** CPU governor available (recommended for AutoSMP; select it in your kernel manager or ROM)
- **Dynamic Fsync 2.0** (`CONFIG_DYNAMIC_FSYNC`, `/sys/kernel/dyn_fsync/Dyn_fsync_active`)
- **maple**, **sio**, and **zen** I/O schedulers available
- **MMC Software CRC toggle**: exposes `/sys/module/mmc_core/parameters/use_spi_crc` (`0644`) for userspace kernel managers
- **Boeffla wakelock blocker** (`CONFIG_BOEFFLA_WL_BLOCKER`, `/sys/class/misc/boeffla_wakelock_blocker/wakelock_blocker`; empty by default)
- **Force USB fast charge** (`CONFIG_FORCE_FAST_CHARGE`, `/sys/kernel/fast_charge/force_fast_charge`; 900 mA on USB SDP, off by default)
>>>>>>> 961fa3a1a38 (docs: add maple, sio, and zen I/O schedulers to README)
- Clean Vanilla+ versioning: `3.10.108-Vanilla+-v1.1.2`

## Compatibility

- Device: Moto G4 Play XT1603 (`harpia`, MSM8916)
- Tested on **Havoc-OS 3.11** and **LineageOS 17.1** (Android 10)
- The installer requires **Android 10 (SDK 29)** and cancels on older or newer Android versions

## Build

Built with the LineageOS 17.1 ARM GCC 4.9 toolchain using
`arch/arm/configs/harpia_defconfig`.

See [BUILD_GUIDE.md](BUILD_GUIDE.md)

## Changelog

See [CHANGELOG.md](CHANGELOG.md).

## Releases

Prebuilt TWRP-flashable zips are available on the
[Releases](https://github.com/yurisantos-dev/VanillaPlus-harpia/releases) page.

## Credits

- LineageOS and Motorola MSM8916 kernel sources
- Adreno Idler by arter97
- AutoSMP by Rauf Gungor (mrg666), based on msm_mpdecision by Dennis Rassmann
  (showp1984), with neobuddy89 updates
- Dynamic Sync Control v2.0 by Paul Reioux (faux123)

## License

GPL-2.0 — see [COPYING](COPYING).
