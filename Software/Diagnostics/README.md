# MiniVerb v1.1 stereo diagnostic firmware

Independent 440 Hz (left) and 880 Hz (right) sine waves at -20 dBFS peak,
48 kHz, 48-frame blocks. No input signal is routed to either output;
all five knobs are ignored. Input peaks are metered separately via
USB CDC roughly once per second, in percent of full scale.

## Test

1. Back up your original firmware and keep the working MkII binary. With
   Eurorack power disconnected, use the Daisy Bootloader and Web Programmer
   to flash `MiniVerbStereoTest.bin` (BOOT_QSPI), as with the MkII firmware.
2. Disconnect USB before reconnecting Eurorack power. Start with your
   monitor volume low. Listen to OUT L (440 Hz) and OUT R (880 Hz) separately.
   No input patch is required. This tests output paths independently.
3. Patch a continuous moderate-level audio signal into only IN L, then only
   IN R. The onboard Daisy Seed USER LED indicates input detection. Once per
   second: one flash = L, two = R, three = both, no flashes = neither.
   Allow a second or two after changing cables. The threshold is 1% FS peak
   (-40 dBFS). If using USB serial while rack-powered, verify that your
   particular hardware supports simultaneous rack and USB connections first;
   the USER LED works without USB. USB alone may not power the rack's +/-12 V
   analog op-amps, so USB-only audio results can be misleading.
4. If verified safe to use USB while rack-powered, the serial monitor shows
   raw input peak percentages independently, without any software mixing.
   Try the same source/cable on each input; compare readings to the
   unpatched noise floor. Note that this is not a calibrated voltmeter.
5. Restore the working MkII binary using the same Daisy bootloader DFU mode.

This utility shares the same libDaisy initialization as MkII but omits
all DSP effects. A silent output could still be caused by codec setup,
the Seed, carrier-board analog circuitry, or the physical jack; this
utility isolates input and output paths, not the specific component.

## Build

```sh
git clone --branch v9.0.0 --depth 1 --recurse-submodules https://github.com/daisyaudio/libDaisy.git deps/libDaisy
make -C deps/libDaisy -j4
make -j4
```

Binary: `build/MiniVerbStereoTest.bin`. GitHub Actions also publishes it.
