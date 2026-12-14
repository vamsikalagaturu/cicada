# cicada

Clock, world clock, timers, stopwatch and reminders for Linux and Android, in C with
[raylib](https://www.raylib.com) and GLSL shaders. Nord theme.

- **Clock**: a shader-drawn analog dial with a comet trail behind the second hand, the digital time, week, day and
  how much of today is gone, and what is next.
- **World**: a dot-matrix world map lit by the real sun (subsolar point from NOAA's solar equations), with the
  terminator, city lights after dark and pulsing markers; one card per city with its offset and day.
- **Timer**: several at once; set one by spinning the ring or with presets. Ends ring in the app and, on Android,
  through AlarmManager even when cicada is closed.
- **Stopwatch**: centiseconds, laps with the fastest and slowest marked. Keeps running across restarts.
- **Reminders**: what and when (quick picks, day stepper, hour and minute). Desktop notifications via
  `notify-send`; on Android, exact alarms and notifications, rescheduled after a reboot.
- **Android widgets**, one per tab, each resizable from 2×1 to 4×3 and laid out anew at each size: Clock (time,
  date, world clocks, what is running, next reminder), World clock (a list, or a strip when short and wide),
  Timer (start, pause, reset, +1 min and stop when it rings, preset chips), Stopwatch (start, pause, lap, reset,
  latest laps) and Reminders (upcoming, + opens the editor). Buttons work with cicada closed: each tap is
  written to `files/cmd/` and replayed by the app (`model_commands`) the next time it opens.
- Animated aurora background that takes each tab's colours.

## Install

The [latest release](https://github.com/vamsikalagaturu/cicada/releases/latest) has `cicada.apk` (Android 12+) and
`cicada-linux-x86_64`. Both check for updates once a day; Settings (the gear) checks on demand and installs one.

## Build

`platform/fetch.sh` downloads the pinned raylib and nanosvg (`platform/versions.sh`) into `thirdparty/`.

- **Linux**: `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build`, then
  `./build/cicada`. State lives in `~/.local/share/cicada`.
- **Android 12+**: `platform/android/build.sh` (no Gradle; needs the SDK and NDK 28.2 under `~/Android/Sdk`) writes
  `~/.cache/cicada/android/out/cicada.apk`. `ABIS=x86_64` builds for the emulator only.

## Headless screenshots

`CICADA_SHOT=/abs/out.png` renders offscreen at `CICADA_SIZE` (default `1180x760`) and exits. `CICADA_TAB=0..4`,
`CICADA_MODAL=city|remind`, `CICADA_ALERT=1`, and `CICADA_DEMO=1` (sample data, never saved). On Android a file named
`demo` in the app's files folder does what `CICADA_DEMO` does.

## Release

Raise `project(cicada VERSION ...)` in `CMakeLists.txt`, add the version's section to `CHANGELOG.md`, and merge to
`main`: `.github/workflows/release.yml` publishes it. `platform/release.sh` does the same by hand.

## Licence

cicada: MIT (`LICENSE`). raylib: zlib. nanosvg: zlib. Inter and JetBrains Mono: SIL Open Font License (`assets/*-LICENSE.txt`). Lucide icons: ISC (`assets/icons/LICENSE`).
World map: Natural Earth 1:110m land, public domain (`tools/gen_worldmask.py`).
