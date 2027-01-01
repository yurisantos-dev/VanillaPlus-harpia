# Vanilla+ Kernel — Moto G4 Play (harpia)

Vanilla+ is a custom kernel for the **Moto G4 Play (`harpia`)** based on the
LineageOS MSM8916 Linux 3.10.108 kernel.

## Features

- CPU overclocked up to **1593 MHz**
- SysFS **voltage offset** control: `/sys/kernel/cpr_voltage/voltage_offset_mv` (-150 to +50 mV, clamped to 800–1350 mV); corner values at `/sys/kernel/cpr_voltage/corners_mv`
- Adreno GPU overclocked up to **533 MHz**
- **Adreno Idler** available
- **AutoSMP** CPU hotplug (CPU cores scale between 1 and 4 based on load)
- **Dynamic Fsync 2.0**
- **Maple**, **SIO**, and **Zen** I/O schedulers available
- **MMC Software CRC toggle**
- **Boeffla wakelock blocker** empty by default
- **Force USB fast charge** 900 mA on USB SDP, off by default.
- **TCP Westwood** congestion control (default)
- **blu_active**, **impulse**, and **alucard** CPU governors available
- Clean Vanilla+ versioning: `3.10.108-Vanilla+-v1.2.0`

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
- Maple I/O scheduler by Joe Maples (frap129)
- SIO I/O scheduler by Miguel Boton
- Zen I/O scheduler by Brandon Berhent

## License

GPL-2.0 — see [COPYING](COPYING).
