# OpenOSD-X

Firmware for an STM32G431KB analog OSD + 5.8 GHz VTX (RTC6705 modulator + external PA) that
talks to Betaflight over MSP (DisplayPort OSD + MSP VTX). C, STM32 HAL/LL, CMake + Ninja.

## Layout

- `Src/Core/Src/` application: `main.c` (video sync state machine, canvas, main loop), `videosignal_gen.c`
  (internal PAL/NTSC generator used when no camera), `msp.c` (MSP parser / DisplayPort), `mspvtx.c`
  (VTX table handshake with the FC, MSP master side), `vtx.c` (PA closed loop: VREF DAC vs VPD detector ADC),
  `rtc6705.c` (SPI driver), `setting.c` (flash-persisted settings), `target.c` (per-target VPD table and power levels),
  `cli.c` (DEV_MODE-only serial CLI).
- `Src/Core/Inc/target.h` per-target constants (`TARGET_BREAKOUTBOARD`, `TARGET_RTC76401`, `TARGET_NOVTX`).
- `scripts/` PC tools: `flashOpenOSD-X.py` (flash over Betaflight serial passthrough), `SerialPassthrough.py`, `string2hex.py`.
- `doc/` reference schematics (PDF). Flash memory map and setup steps are in `README.md`.

## Build

```
mkdir build && cd build
cmake -G Ninja -DTARGET=rtc76401 -DCMAKE_BUILD_TYPE=Release ..      # add -DDEV_MODE=ON for the CLI/diag build
ninja
```

- `TARGET` is one of `breakoutboard` (default), `rtc76401`, `novtx`; `-DRESOLUTION_HD=ON` for the HD canvas.
- Needs `arm-none-eabi-gcc`, `cmake`, `ninja`, `python` and `srec_cat` (srecord) on PATH. The post-build step
  crops the app to 0x08004200-0x0801B000, writes the size (0x16E00) and STM32 CRC header at 0x08004000, and adds
  the board/version strings at 0x08004080/0x08004090. If srec_cat is unavailable the same header can be produced
  with a small Python script (CRC32 poly 0x04C11DB7, init 0xFFFFFFFF, little-endian words, region FF-filled).
- Output: `build/openosd-x_<target>_<sd|hd|dev>_v<ver>.hex`. The bootloader (0x08000000-0x08003FFF) is a separate
  image flashed once with ST-LINK and validates the header before jumping to 0x08004200.
- Source files use LF line endings.

## Flashing / talking to the board

- Normal path: `python scripts/flashOpenOSD-X.py <hex> -p COMx` with the FC connected over USB and the OSD UART set
  to **VTX (MSP + DisplayPort)** in Betaflight. The script enables Betaflight serial passthrough, sends MSP_REBOOT
  (the app jumps to the bootloader) and drives the STM32-style UART bootloader.
- The passthrough link drops bytes; expect write failures at random pages. Recovering needs an aggressive resync
  (feed 0x7F until ACK, the bootloader may be mid-frame) and re-erasing/rewriting the affected 2 KB page. Verify with READ_MEMORY.
- Bootloader `GO 0x08004200` starts the app without a power cycle. In a DEV_MODE build `reboot_dfu` re-enters the bootloader.
- While the FC is in passthrough it does not answer MSP on USB; only an FC power cycle exits passthrough.
- The OSD runs its VTX-table handshake with the FC only at OSD boot. After reflashing or power-cycling the FC,
  power-cycle the OSD (FC first, then OSD) or Betaflight shows the VTX as not ready / an empty table.
- Betaflight only streams DisplayPort OSD when the OSD video format is **HD** and the build has the HD OSD option.

## DEV_MODE build

Replaces MSP on the UART with a text CLI (115200, CR/LF terminated, reachable through FC passthrough) and draws a
diagnostic page on the video output. Commands: `status` (freq, VPD mV, target, VREF mV, temp), `vtx_set <MHz> <vpd-mV>`,
`vref_set <mV|-1>` (force VREF DAC, pauses the loop), `rtc_read/rtc_write <addr-hex> [value-hex20]`, `video`
(sync state, generator flag, line count, format), `video_fmt <0|1>`, `osd_en`, `reboot_dfu`, `help`.

## Hardware facts worth knowing

- **RTC6705A** (2024 "A" silicon): writing Synthesizer Register A or the State register restarts a multi-second
  calibration and Register B (channel) reverts to the 5865 MHz default; register writes during calibration are
  dropped. `vtx.c`/`rtc6705.c` therefore reset only at first init, write only Register B on channel changes, wait for
  5 consecutive standby reads, and verify/rewrite Register B after the PLL settle. Do not reintroduce the Register A write.
  STATE register: 0 reset, 1 power-on cal, 2 standby (normal running), 3 VCO cal. Register readback works for most
  registers; Register A reads 0 in steady state on some parts.
- **RTC76401 PA (rtc76401 target)**: VREF is a bias *enable* per its datasheet (off <0.4 V, on 2.8-3.3 V), not a linear
  power control. Turn-on is a cliff around 2.1-2.3 V; the closed loop can hold ~12-18 dBm there, 20-28 dBm is unstable,
  and >2.4 V is saturation (~+30 dBm). The seeded VPD table in `target.c` is a datasheet estimate, not a calibration.
  Reducing RTC6705 drive via register 7 does not lower the saturated output.
- The PA detector (VPD) must reach PA0 (ADC2_IN1); VREF is DAC1_OUT2 on PA5; camera video enters on PA7 and the
  sync comparator input is PA3, fed from the OPAMP2 output on PA6 through a 100 R / 560 pF filter.
- The VPD loop steps VREF 1 mV (|error| < 100 mV) or 10 mV per 10 ms and saves the settled VREF as `vref_init`.
