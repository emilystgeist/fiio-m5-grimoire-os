# FiiO M5 Grimoire OS Mod

<p align="center">
  <img src="screenshots/home.png" width="160" alt="Home Carousel" />
  <img src="screenshots/lock.png?v=2" width="160" alt="Pentagram Lock Screen" />
  <img src="screenshots/playing.png" width="160" alt="Now Playing" />
  <img src="screenshots/launcher.png" width="160" alt="Grimoire Launcher" />
</p>
<p align="center">
  <img src="screenshots/scrying.png" width="160" alt="Scrying Orb Visualizer" />
  <img src="screenshots/kaoss.png" width="160" alt="Kaossilator Drone Synth" />
  <img src="screenshots/moon.png" width="160" alt="Occult Moon Clock" />
</p>


A non-destructive custom UI theme, `LD_PRELOAD` Home-carousel launcher hook, and native MIPS (`240x240` RGB565) homebrew app suite for the **FiiO M5** (Ingenic X1000E + AK4377 DAC).

## Features
- **100% Non-Destructive Overlay (`mount --bind`):** Leaves `/usr/project/bin/player` and `/usr/project/res` untouched on flash. Creating an empty `boot_stock` file on the root of the microSD card reverts the device to pure stock on the next boot.
- **Custom Home Carousel & `M5 GRIMOIRE APPS` Launcher (`m5_launcher`):**
  - Replaces the unused Recording tile on the Home carousel with a custom **Apps** astrolabe sigil via an in-memory MIPS32 trampoline (`libm5launcher.so` at `0x510d80`).
  - Scans `/mnt/sd_0/apps/*.sh` dynamically with touch-swipe scrolling and exclusive touchscreen grab (`EVIOCGRAB`).
- **Native `240x240` Homebrew Apps:**
  - **`Scrying_Orb` (`m5_scry`):** Real-time audio visualizer tapping `snd_pcm_writei` / `snd_pcm_mmap_writei` into `/dev/shm/m5_audio_pcm`, featuring a scrolling `Artist - Song` marquee, slow alchemical palette morphing, and 4 touch-switchable modes (*Pentagram Orb*, *Lissajous Mirror*, *Astral Spectrum*, and *Triggered CRT Oscilloscope*).
  - **`Drone_Synth` (`m5_kaoss`):** Kaossilator-style X/Y touch synthesizer quantized to a 2-octave D Phrygian Dominant scale with a 2-pole resonant low-pass filter, `DRONE` latch toggle, live `Vol+`/`Vol-` gain control, and direct AK4377 DAC initialization (`0x20003424` / `0x20003429`).
  - **`Moon_Clock` (`m5_moon`):** Real-time astronomical lunar phase terminator disc, illumination percentage, and Chaldean planetary hour ruler.
  - **`Calculator` (`m5_calc`):** `4x5` touchscreen calculator.
- **Cohesive Ritual Theme:** 61-frame animated pentagram boot sequence, shutdown seal, cosmic nebula digital lock screen with live RTC lunar phase rendering (`m5_lockmoon`), 4 custom analog watch faces, luminance-tinted Now Playing controls, and 7 unified Home icons.

## Last.fm Scrobbling (`.scrobbler.log`)

`libm5launcher.so` automatically logs tracks listened to for **30+ seconds** into `/mnt/sd_0/.scrobbler.log` using the standard Rockbox **Audioscrobbler 1.1** format (`#AUDIOSCROBBLER/1.1`):

1. **Inspect on Device:** Open **Apps -> Scrobble_Log** to view your total scrobble count, your 5 most recent scrobbled tracks, or clear the log after uploading.
2. **Upload to Last.fm:** Submit `.scrobbler.log` using any of these working methods:
   - **Included ADB/File Uploader (`scripts/upload_scrobbles.py`):** Run `python3 scripts/upload_scrobbles.py --clear` (or omit `--clear` to keep the log) to pull `/mnt/sd_0/.scrobbler.log` over ADB (or pass a path on your microSD card) and submit directly to [ListenBrainz](https://listenbrainz.org) (which can also relay scrobbles automatically to Last.fm via **Settings -> Connect services**).
   - **[Scrubbler 2](https://github.com/Scrubbler-Dev/Scrubbler-2):** Actively maintained cross-platform desktop app (`linux-x64`, `win-x64`, `osx-x64`) with plugin support for importing Rockbox `.scrobbler.log` files.
   - **[QTScrobbler](https://qtscrob.sourceforge.net/):** Classic cross-platform desktop uploader for Rockbox `.scrobbler.log` files.

## Building & Deploying
1. Cross-compile all MIPS binaries using `mipsel-rockbox-linux-gnu-gcc` (or any MIPS32 little-endian glibc toolchain):
   ```bash
   ./scripts/build.sh
   ```
2. Enable ADB on the FiiO M5 (**System settings -> About M5 -> tap Firmware Version 7 times**), then deploy:
   ```bash
   ./scripts/install_adb.sh
   ```

## Recovery / Stock Fallback
Create an empty file named `boot_stock` at the root of the microSD card (`/mnt/sd_0/boot_stock`) and reboot to bypass all bind-mounts and `LD_PRELOAD` hooks.
