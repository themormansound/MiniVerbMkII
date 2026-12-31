# MiniVerb MkII — experimental stereo firmware

For the **through-hole MiniVerb v1.1**, with a 64 MB SDRAM Daisy Seed (Jim's board: Seed 1.1 / Rev 5, WM8731). No front-panel or carrier PCB changes are required. Not compatible with the three-knob mono MiniVerb v2.1.

The original hardware and Arduino sketches remain untouched.

## Controls

The five original potentiometers, in ADC order:

| Original label | New assignment | Physical Seed pin | libDaisy GPIO |
|---|---|---|---|
| Dry | FX select | 22 | D15 / A0 |
| Wet | Dry/wet | 23 | D16 / A1 |
| Feedback | Parameter A | 24 | D17 / A2 |
| Jitter | Parameter B | 25 | D18 / A3 |
| LPF | Parameter C | 26 | D19 / A4 |

Selector divides the knob's electrical travel into eleven equal bins (approximately 25 degrees apart on a 270 degree pot). Check clockwise direction on the physical unit; if reversed, invert the selector in the audio callback. A 30 ms dwell and hysteresis suppress mode chatter. Switching fades to dry, resets the lightweight effect state, then fades back to wet. CloudSeed state is retained when inactive, so an old tail can briefly return upon reselecting it.

| Slot (CCW to CW) | Effect | A | B | C |
|---:|---|---|---|---|
| 0 | Bypass | — | — | — |
| 1 | Stereo CloudSeed | Decay | Late diffusion | Modulation |
| 2 | Hall (4-line FDN, not the stock ReverbSc) | Decay | Modulation | Brightness |
| 3 | Shimmer | Decay | Octave feedback | Brightness |
| 4 | Ping-pong | Time | Feedback | Brightness |
| 5 | Tape-style echo | Time | Feedback | Brightness |
| 6 | Chorus | Rate | Depth | Stereo spread |
| 7 | Flanger | Rate | Depth | Feedback |
| 8 | Phaser | Rate | Depth | Feedback |
| 9 | Bitcrusher | Bit depth reduction | Sample-rate reduction | Brightness |
| 10 | Tremolo | Rate | Depth | Stereo spread |

## Build (ARM GNU toolchain, GNU Make, Git, dfu-util)

From this directory:

```sh
git clone --branch v9.0.0 --depth 1 --recurse-submodules https://github.com/daisyaudio/libDaisy.git deps/libDaisy
make -C deps/libDaisy -j4
make -j4
```

This builds **build/MiniVerbMkII.bin** and an ELF/map. Default is BOOT_QSPI (external flash) so the program isn't constrained by the Seed's 128 KB internal flash. Libraries are built from the pinned libDaisy release.

### Flash

The QSPI program requires the matching Daisy bootloader in internal flash. Back up your existing working firmware/source before replacing it. If you already have a compatible Daisy bootloader, skip the installation step. Otherwise, put the Seed into STM32 DFU mode (hold BOOT, press/release RESET, release BOOT), connect USB, then:

```sh
make program-boot
```

This replaces the existing internal-flash application with the libDaisy bootloader. Enter the Daisy bootloader's DFU upload mode (see [Daisy bootloader documentation](https://docs.daisy.audio/tutorials/_a7_Getting-Started-Daisy-Bootloader)), then run:

```sh
make program-dfu
```

Do not flash the QSPI application directly using STM32 internal flash programming. If you need to go back, use STM32 DFU mode to reflash your original MiniVerb firmware. Follow Daisy's documentation for your bootloader version.

### First hardware test

Disconnect downstream speakers or use low monitoring volume. Start in bypass, confirm both channels and knob mapping. Then try Hall and delay before CloudSeed and shimmer. On USB serial (CDC), logging reports mode, peak callback CPU load and deadline overruns once per 500 ms; the onboard LED indicates load >=85% or a recorded overrun. A 48-frame stereo block at 48 kHz has a 1 ms deadline. Test every mode and all control extremes, especially CloudSeed, before use in a performance. No physical Daisy was available during development.

### Host smoke tests

```sh
bash tests/run.sh
```

Runs all eleven modes, parameter sweeps, selector transitions, finite output / bounds checks, wet-tail detection and tests for heap allocations in the audio processing loop, with ASan and UBSan.

## Implementation and upstream credits

- Original MiniVerb board and firmware: Benjamin Joseph Jiao, https://github.com/benjiaomodular/MiniVerb (MIT).
- Cloud Seed algorithm: Valdemar Erlingsson, MIT; Daisy stereo port: Erwin Coumans, https://github.com/erwincoumans/DaisyCloudSeed, commit 70c1fc3940322759ca214d25619ef2208e5ae6cd. Vendored source and MIT license in vendor/CloudSeed. Local changes initialize previously uninitialized state, clamp delay reads, cache the seeded late-delay values to prevent heap allocation during parameter changes, and retain fixed two delay lines per channel. The adapter initializes after SDRAM, prewarms the algorithm and uses a bounded aligned allocation pool. Upstream output is wet-only in this wrapper; the mixer is shared by all effects.
- Other effects are independent implementations in src/dsp.hpp. Classic hall is a new FDN rather than identical to the original ReverbSc.
- Large buffers and CloudSeed pool use SDRAM. Only one effect runs at a time; parameter changes are smoothed and CloudSeed parameters update at a limited rate. This is an experimental firmware, not a hardware-validated release.
