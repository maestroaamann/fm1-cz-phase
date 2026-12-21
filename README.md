# CZ-PHASE — 1984 Phase Distortion Polysynth for M-VAVE FM-1

**CZ-PHASE** is a custom 8-voice Phase Distortion (PD) synthesizer firmware for the **M-VAVE FM-1** (JieLi AC791N / WL82), inspired by the classic 1984–1986 Casio CZ-101, CZ-1000, CZ-5000, and CZ-1 hardware synthesizers.

Built on [fm1-base](https://github.com/charlesvestal/fm1-base) with zero proprietary JieLi Bluetooth blobs (`ble_stack = "own"`), dual-flash (`0x856014` / `0xB36014`) and newer ST7789V display support, USB Audio, USB-MIDI, TRS MIDI IN, and BLE-MIDI.

## Screenshots

| Home & Live PD Scope | DCO Waveforms (`RSW+SAW`) | DCW Envelope | Write User Patch (`U00..U63`) |
| :---: | :---: | :---: | :---: |
| ![Home](docs/img/screen-home.png) | ![DCO](docs/img/screen-dco.png) | ![DCW](docs/img/screen-dcw.png) | ![Save](docs/img/screen-save.png) |

## Features

- **Authentic 8-Voice Phase Distortion Engine (`dsp/cz_dsp.c`)**:
  - All **8 classic CZ waveforms**: `SAW`, `SQR` (Square), `PLS` (Pulse), `DBL` (Double-Sine), `SPL` (Saw-Pulse), `RSW` (Resonant Saw), `RTR` (Resonant Triangle), and `RTP` (Resonant Trapezoid).
  - **Dual alternating wave pairs** (`W1 + W2`) per oscillator on both DCO 1 and DCO 2.
  - **5 Line / Modulation modes**: `1`, `1+1'` (detuned pair), `1+2'` (full dual DCO), `RING` (Ring Modulation), and `NOIS` (Phase Noise Modulation for breathy flutes, winds, and drums).
  - **Per-voice DCW (Timbre), DCA (Amp), and DCO (Pitch) envelopes** with CZ-1 velocity sensitivity, key-follow, and per-key polyphonic aftertouch (`OFF` / `DCW` / `VIB` / `BOTH`).
  - **Vibrato LFO** with all 4 classic CZ waves (`TRI`, `UP`, `DOWN`, `SQR`) + fade-in delay.
  - **Voice Modes**: `POLY 8`, `UNI 4` (4-voice thick unison stack), and `MONO` with glide.
  - **Stereo Effects**: Stereo BBD Chorus (`OFF`, `CHR I`, `CHR II`, `ENSEM`), Stereo Ping-Pong Delay, and Modulated Hall/Plate Reverb.
- **128 Preset Slots (64 Factory ROM + 64 Saveable User Flash)**:
  - **64 built-in Factory Presets (`P00`–`P63`)** stored permanently in ROM — spanning CZ Brass, Leads, Electric Pianos, Organs, Basses, Fairy Tale / Fantasy Bells, Ring Mod, Strings, Choirs, Pads, Breathy Woodwinds, and 1984 FX.
  - **64 saveable User Internal slots (`U00`–`U63`)** stored across dual A/B flash banks (`OBJ_USER_A` / `OBJ_USER_B`) with a 2-step `SAVE` workflow and user name templates. Factory presets are never overwritten.
- **Vintage 1984 CZ Visual Interface (`app.c`)**:
  - Matte charcoal faceplate, recessed backlit sage-green dot-matrix LCD strip, live real-time Phase Distortion waveform oscilloscope, live ADSR envelope curve graphics, and color-coded CZ tactile tabs.

## Quick Controls

| Control | Function |
| --- | --- |
| **PRESET** encoder | Browse all 128 slots (`P00..P63` Factory + `U00..U63` User Internal) |
| **SEQ** button | Instant Bank Toggle: `PRESET (P00..P63)` ↔ `INTERNAL (U00..U63)` |
| **ALGO** encoder | Directly switch `LINE` mode (`1`, `1+1'`, `1+2'`, `RING`, `NOIS`) |
| **HOME** (Teal) | Live PD Scope + `K1 DCW Env`, `K2 DCW Base`, `K3 DCA Rel`, `K4 Reverb` |
| **EDIT** (Coral) | Toggle `DCO 1/2` (Line, W1, W2, Detune) ↔ `DCO 2/2` (DCO2 W1/W2, Semi, Mix/Mod) |
| **SEL** (Yellow) | Toggle `DCW 1/2` (Base, Env, Atk, Dec) ↔ `DCW 2/2` (Sus, Rel, Vel, Key Follow) |
| **ENV** (Sky) | Toggle `DCA 1/2` (Atk, Dec, Sus, Rel) ↔ `DCA 2/2` (Vel, Pitch Env, Pitch Time, Glide) |
| **FX** (Pink) | Toggle `EFX 1/2` (Chorus, Rev Mix/Size, Spread) ↔ `EFX 2/2` (Delay Mix/Time/FB, Voice) |
| **LFO** | Vibrato LFO (`Wave`, `Rate`, `Depth`, `Delay`) |
| **GLO** | Global (`MIDI Ch`, `Vel Curve`, `Pitch Bend`, `Aftertouch Dest`) |
| **ARP** | A/B Compare (`ORIG` ↔ `EDIT`) |
| **PLAY** | Built-in 1984 synth-pop audition demo |
| **SAVE** | Open 2-step Write to User Internal (`U00..U63`), turn `PRESET` for slot & `K1` for name, press `SAVE` again to confirm |
| **REC** | Short press: All Notes Off; Hold 1s: Toggle Bluetooth MIDI ON/OFF |

## MIDI Implementation

- **Program Change `0–63`**: Load Factory Presets `P00–P63`
- **Program Change `64–127`**: Load User Internal Presets `U00–U63`
- **CC 1**: Mod Wheel (Vibrato) · **CC 64**: Sustain Pedal
- **CC 74**: DCW Env Depth · **CC 71**: DCW Base · **CC 73**: DCW Attack · **CC 72**: DCA Release
- **CC 93**: Chorus Mode · **CC 94**: Delay Mix · **CC 91**: Reverb Mix

## Flashing & Safety

> **IMPORTANT**: Always back up your FM-1's original factory flash first using **M-Flasher** before flashing any custom firmware.
> To enter USB download mode at any time (even for recovery), hold **REC** while powering on the FM-1, then flash `czphase-1.0.0.fwsc` (BLE + USB) or `czphase-usb-1.0.0.fwsc` (USB-only) via M-Flasher.

## Building from Source

```bash
# Host simulator & automated verification suite (31 checks)
python3 /path/to/fm1-base/tools/build.py . --host
./build/host/czphase_host tests/verify.txt build/host

# Release .fwsc packages (BLE + USB-only)
python3 /path/to/fm1-base/tools/build.py . --release 1.0.0
python3 /path/to/fm1-base/tools/build.py . --release 1.0.0 --no-ble
```

## License

MPL-2.0
