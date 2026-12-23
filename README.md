# bomberman-recomp

A native port of **Bomberman** (PSP, Europe, `ULES00469`, Hudson Soft 2006) for
**macOS, Linux, Windows and Android**. The game's MIPS code is statically
recompiled to C with [psprecomp](https://github.com/sp00nznet/psprecomp), and
the PSP firmware the game calls is reimplemented in C on top of
[SDL 3](https://libsdl.org). It is not an emulator: there is no CPU interpreter
or JIT, just a native program built from the game's own code.

> **No game content is included or distributed.** You need your own copy of
> the game, dumped from a UMD you own. The files built from it (`data/`, `gen/`,
> and an APK, which contains the data) are yours alone. Do not share them.

---

## Contents

- [Status](#status)
- [Quick start](#quick-start)
- [Requirements](#requirements)
- [1. Preparing the game data](#1-preparing-the-game-data)
- [2. Building](#2-building)
  - [macOS](#macos) · [Linux](#linux) · [Windows](#windows) · [Android](#android)
- [3. Running](#3-running)
- [Controls](#controls)
- [Saves](#saves)
- [Architecture](#architecture)
- [Repository layout](#repository-layout)
- [Debugging and testing](#debugging-and-testing)
- [Troubleshooting](#troubleshooting)
- [Known issues](#known-issues)
- [Contributing](#contributing)
- [Legal](#legal)
- [License and credits](#license-and-credits)

---

## Status

| Platform           | Built with                 | Verified                                                     |
|--------------------|----------------------------|--------------------------------------------------------------|
| macOS (arm64)      | Apple Clang, SDL 3.4       | Windowed and fullscreen at 60 fps; plays into stages         |
| Linux (arm64)      | GCC 12 (Debian 12), SDL 3.4 | Plays into stages (headless run in Docker)                   |
| Windows (x64)      | MinGW-w64 GCC 12, SDL 3.4  | Boots to the title screen under Wine; not yet run on real Windows |
| Android (arm64)    | NDK 28.2, SDL 3.4          | Plays into stages on the emulator, with touch controls       |

**What works:** boot logos, title screen, menus, the world map, Normal Game
stages (movement, bombs, enemies), Battle Game against CPU players, music and
sound effects, saving and loading (save from the stage menu, then the next start
loads it), keyboard, gamepad and touch input, and fullscreen.

**What doesn't (yet):** see [Known issues](#known-issues). The opening movie
isn't played, and the world-map planets render as a tangle.

## Quick start

```sh
git clone https://github.com/rjovieira/bomberman-recomp.git
cd bomberman-recomp
./setup.sh "/path/to/Bomberman (Europe) (En,Fr,De,Es,It).iso"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/bomberman
```

On Windows, from a "Developer Command Prompt for VS":

```bat
git clone https://github.com/rjovieira/bomberman-recomp.git
cd bomberman-recomp
setup.cmd "C:\path\to\Bomberman (Europe) (En,Fr,De,Es,It).iso"
cmake -S . -B build
cmake --build build --config Release
build\Release\bomberman.exe data
```

## Requirements

| Needed for       | What                                                                   |
|------------------|------------------------------------------------------------------------|
| Everything       | Git, CMake ≥ 3.16, a C11 and C++17 compiler (Clang, GCC or MSVC)       |
| `setup.sh`       | A POSIX shell with `dd` and `find` (macOS, Linux, WSL)                 |
| `setup.cmd`      | Windows 10 or 11 (uses the built-in Windows PowerShell)                |
| SDL 3            | Used if installed (3.4 or later); otherwise CMake downloads SDL 3.4.22 and builds it |
| Android          | Android SDK (platform 35), NDK 28.2.13676358, JDK 17 or newer          |

The recompiled game is about 53 MB of C. A release build takes a few minutes
and roughly 4 GB of RAM. Debug builds are too slow to play, so always build
`Release`.

### The game image

The European release, `ULES00469`. The tested dump:

| File                                         | Size (bytes) | SHA-1                                      |
|----------------------------------------------|--------------|--------------------------------------------|
| `Bomberman (Europe) (En,Fr,De,Es,It).iso`    | 156,139,520  | `016faf02668ec745bca9b56441d54876e6ee0fb5` |

Other regions (US `ULUS10121`, Japan) have different code and **will not
work** with this repository's addresses.

## 1. Preparing the game data

```sh
./setup.sh "/path/to/Bomberman (Europe) (En,Fr,De,Es,It).iso"     # macOS, Linux, WSL
```

```bat
rem Windows
setup.cmd "C:\path\to\Bomberman (Europe) (En,Fr,De,Es,It).iso"
```

Both scripts do the same four things, once:

1. Builds the `allegrexrecomp` tool from the vendored `psprecomp/`.
2. Copies every file off the disc into `data/disc/`.
3. Relocates `PSP_GAME/SYSDIR/BOOT.BIN` (the game's executable) to its load
   address and writes the memory image to `data/boot.img`.
4. Recompiles that executable to C in `gen/` (about 55,000 functions).

`BOOT.BIN` on this disc is unencrypted, so **no keys or firmware are needed**.

`data/` and `gen/` serve every platform, so you can copy them to another
machine instead of running the setup again. Both are git-ignored. (On
Windows, `gen/` gets CRLF line endings; otherwise the output is identical.)

`setup.cmd` needs CMake and a C compiler on `PATH`: run it from a "Developer
Command Prompt for VS", or from a shell where MinGW's `gcc` is reachable.

## 2. Building

Every desktop build is the same two CMake commands. Only the toolchain changes.

### macOS

```sh
brew install cmake sdl3          # SDL is optional; it is fetched if missing
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

The result is a plain binary, `build/bomberman`, not an `.app` bundle.

### Linux

SDL 3 is fetched and built from source unless your distribution ships 3.4 or
later. To build it with X11, Wayland and audio support, install its
development headers first. On Debian or Ubuntu:

```sh
sudo apt install build-essential cmake ninja-build pkg-config \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev \
  libxtst-dev libxkbcommon-dev libwayland-dev wayland-protocols libegl-dev \
  libgl-dev libdrm-dev libgbm-dev libasound2-dev libpulse-dev \
  libpipewire-0.3-dev libudev-dev libdbus-1-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### Windows

**MSVC** (Visual Studio 2022, "Desktop development with C++"):

```bat
cmake -S . -B build
cmake --build build --config Release
```

**MinGW-w64**, either natively (MSYS2) or cross-compiled from Linux or WSL with
the provided toolchain file:

```sh
sudo apt install gcc-mingw-w64-x86-64-posix g++-mingw-w64-x86-64-posix cmake ninja-build
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake-mingw64.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-win
```

To distribute it, put `bomberman.exe` and `SDL3.dll` (copied next to the exe
by the build) in a folder, with `data/` beside them. MinGW builds link their
runtime statically, so no other DLLs are needed.

### Android

The APK includes the game data, so run `setup.sh` first.

```sh
cd android
echo "sdk.dir=$HOME/Library/Android/sdk" > local.properties   # or set ANDROID_HOME
./gradlew assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

- Gradle compiles the native code through the same top-level `CMakeLists.txt`,
  producing `libmain.so` (the game) and `libSDL3.so`.
- `JAVA_HOME` can point at Android Studio's bundled JDK
  (`/Applications/Android Studio.app/Contents/jbr/Contents/Home` on macOS).
- Only `arm64-v8a` is built. Add ABIs to `abiFilters` in
  `android/app/build.gradle` if you need them.
- On first launch the game unpacks its data (about 150 MB) to the app's
  internal storage, which takes a few seconds.
- For `assembleRelease` you need your own signing configuration.

## 3. Running

```sh
./build/bomberman [DATA_DIR] [options]
```

`DATA_DIR` defaults to `data/` in the working directory, then `data/` beside
the executable.

| Option                       | Effect                                                             |
|------------------------------|--------------------------------------------------------------------|
| *(none)*                     | Play in a 960×544 window (2× the PSP's 480×272 screen)             |
| `--headless SECONDS`         | No window or sound. Run, write `shot_NN.ppm` once a second, then print a report |
| `--script "T:BTN+BTN,..."`   | Press buttons at T seconds, for 0.1 s each (`UP DOWN LEFT RIGHT CROSS CIRCLE SQUARE TRIANGLE L R START SELECT`) |
| `--seconds N`                | Quit a windowed run after N seconds and save the frame to `window.bmp` |

Example: boot, skip the logos and open the main menu without a screen:

```sh
./build/bomberman data --headless 20 --script "6:START,8:START,10:CROSS"
```

## Controls

| PSP            | Keyboard      | Gamepad (any SDL-supported) |
|----------------|---------------|-----------------------------|
| D-pad          | Arrow keys    | D-pad or left stick         |
| ✕ (confirm)    | Z             | A / Cross (south)           |
| ○ (back)       | X             | B / Circle (east)           |
| □              | A             | X / Square (west)           |
| △              | S             | Y / Triangle (north)        |
| L / R          | Q / W         | Shoulder buttons            |
| START          | Enter         | Start                       |
| SELECT         | Backspace     | Back / Select               |

| Key                 | Action                         |
|---------------------|--------------------------------|
| F11 or Alt+Enter    | Toggle fullscreen              |
| F12                 | Save `screenshot.ppm`          |
| Esc                 | Quit                           |

**Touch:** on a touch screen (Android, or a touch-enabled PC) an on-screen pad
appears at the first touch. The d-pad is on the left, the face buttons on the
right, L/R in the top corners, and SELECT/START at the bottom.

## Saves

The game saves to a virtual Memory Stick:

| Platform        | Location                                                                 |
|-----------------|--------------------------------------------------------------------------|
| Desktop         | `DATA_DIR/ms/PSP/SAVEDATA/<game code><save name>/`                       |
| Android         | The app's internal storage, `files/data/ms/PSP/SAVEDATA/` (removed on uninstall) |

Files are stored exactly as the PSP's savedata utility writes them, one folder
per save.

---

## Architecture

### Overview

```
           build time                                     run time
 ┌──────────────────────────────┐        ┌────────────────────────────────────────────┐
 │ game.iso                     │        │ bomberman (native executable / libmain.so)  │
 │   └ BOOT.BIN (MIPS PRX)      │        │                                            │
 │        │ setup.sh            │        │  src/main.c   SDL3 frontend                 │
 │        ▼                     │        │    window · input · audio · main loop       │
 │ allegrexrecomp               │        │        │            ▲                       │
 │   relocate → data/boot.img   │        │        ▼            │ frames, PCM           │
 │   emit     → gen/*.c  ───────┼──────▶ │  gen/*.c      recompiled game code          │
 │ disc files → data/disc/      │        │        │ syscall (by NID)                   │
 └──────────────────────────────┘        │        ▼                                    │
                                         │  psprecomp runtime (vendored)               │
                                         │    CPU state · 32 MB guest memory           │
                                         │    HLE firmware: threads, files, savedata,  │
                                         │    audio, display, GE (software GPU), zlib  │
                                         │        │ ATRAC frames                       │
                                         │        ▼                                    │
                                         │  third_party/at3_standalone (LGPL)          │
                                         │    ATRAC3/ATRAC3plus decoder, from FFmpeg   │
                                         └────────────────────────────────────────────┘
```

### Static recompilation (build time)

The PSP runs a MIPS32 CPU (Allegrex) with an FPU and a vector unit (VFPU).
`allegrexrecomp emit` reads the game's executable and:

1. **Finds functions** from the entry point, the relocation table and call
   targets: about 55,000 in this game.
2. **Translates every instruction to C** that operates on a global CPU state
   (`psp_cpu.r[]`, FPU and VFPU registers). Branches become `goto`s, calls
   become C calls, and branch delay slots are reordered as the hardware
   executes them.
3. **Turns indirect calls** (function pointers, vtables) into a lookup from a
   guest address to a C function, through `gen/bomberman_register.c`.
4. **Turns firmware imports** (`syscall` stubs) into calls to
   `psp_hle_call(nid)`, where the NID is the first 32 bits of the SHA-1 of the
   firmware function's name.

The executable is a relocatable PRX whose relocations are segment-relative, so
`setup.sh` relocates it to `0x08804000` (where a PSP would load it) before
emitting. `BASE` in `src/main.c` must match `setup.sh`.

The generated code is compiled like any other C. The C compiler optimises it,
and the result runs much faster than a real PSP.

### Runtime (psprecomp)

The runtime provides what the game expects from the PSP:

| Subsystem          | What it does                                                                |
|--------------------|-----------------------------------------------------------------------------|
| Memory             | Guest RAM, VRAM and scratchpad as host buffers; checked accesses that report the first bad address with all registers |
| Threads            | `sceKernel*` threads, semaphores, event flags, callbacks and delays. Each guest thread is a host thread, and a single CPU "baton" lets one run at a time, as on the PSP's single core |
| File I/O           | `disc0:` maps to `data/disc/`, and `ms0:` maps to `data/ms/`             |
| Savedata/dialogs   | `sceUtilitySavedata*` reads and writes host files; message dialogs auto-confirm |
| Display + GE       | A software rasteriser for the PSP's GPU display lists: transform, skinning, lighting, back-face culling, texturing (including CLUT, swizzle, DXT), blending, alpha/depth tests |
| Audio              | `sceAudio*` PCM output, plus the SAS mixer the game uses for sound effects   |
| ATRAC              | `sceAtrac*`: the music. The runtime parses the tracks (start, loops, end) and hands each frame to a decoder the frontend supplies through `psp_atrac_set_codec()` |
| Misc               | zlib inflate, UMD status, system parameters (English, ✕ confirms), power and Wi-Fi stubs |

### Frontend (`src/main.c`)

- **Startup:**
  1. Load `boot.img` into guest memory at `BASE`.
  2. Register the recompiled functions.
  3. Point the I/O layer at `DATA_DIR`.
  4. Start the module at its entry point, with `$gp` taken from its module info.
- **Main loop:** run on the host's main thread at 60 Hz. Each pass:
  1. Yield the CPU baton to the guest threads.
  2. Poll SDL events.
  3. Write the controller state.
  4. Copy the PSP framebuffer (480×272, ABGR8888) into a streaming texture.
  5. Present it letterboxed.

  The guest's vblank waits are paced to a real 59.94 Hz clock. Vsync is off,
  because presenting must not hold the CPU baton for a whole frame.
- **Music:** `src/atrac_codec.cpp` adapts the ATRAC3/ATRAC3plus decoders in
  `third_party/at3_standalone` (FFmpeg's, as packaged by PPSSPP) to the
  runtime's codec interface, converting their float output to s16.
- **Audio:** each of the PSP's 8 output channels feeds its own SDL audio stream
  on one device. A channel that queues more than ¼ s is cleared, so latency
  can't build up.
- **Input:** keyboard, gamepad and touch are OR-ed into one PSP button mask.
  The left stick also drives the analogue nub and the d-pad.
- **Android:** `BombermanActivity` (an `SDLActivity`) loads `libSDL3.so` and
  `libmain.so`. The game reads files with `fopen`, which can't open APK
  assets, so on first start `android_unpack()` copies the data listed in
  `data/files.txt` to internal storage. The copy is redone when the list
  changes or a previous copy was interrupted.

---

## Repository layout

```
bomberman-recomp/
├── CMakeLists.txt         # builds the game; fetches SDL 3 if needed; Android/Windows specifics
├── setup.sh               # ISO → data/ (disc files, boot.img) + gen/ (recompiled C)
├── setup.cmd              # the same, for Windows
├── cmake-mingw64.cmake    # toolchain file for Windows cross-builds
├── src/main.c             # SDL 3 frontend: window, input, audio, main loop, headless mode
├── src/atrac_codec.cpp    # plugs the ATRAC decoder into psprecomp
├── third_party/at3_standalone/  # ATRAC3/ATRAC3plus decoder (FFmpeg via PPSSPP), LGPL 2.1+
├── android/               # Gradle project (SDL's Android glue + BombermanActivity)
├── psprecomp/             # vendored: recompiler + runtime (see below)
├── data/                  # (generated, ignored) disc files, boot.img, files.txt, saves
└── gen/                   # (generated, ignored) recompiled game code
```

`psprecomp/` is a plain copy of commit
[`0ad0a57`](https://github.com/rjovieira/psprecomp/commit/0ad0a5758db113ab0c198ad36a1665c030bece23)
on the `bomberman` branch of
[rjovieira/psprecomp](https://github.com/rjovieira/psprecomp), a fork of
[sp00nznet/psprecomp](https://github.com/sp00nznet/psprecomp). That branch adds
the firmware calls and fixes this game needed: savedata, zlib, the ATRAC
framework, GPU skinning and culling, the MinGW thread-local fix, and others.

It is vendored rather than a submodule because this repository uses SHA-256
object IDs, and Git can't link a SHA-1 repository into a SHA-256 one. To
update it, replace the directory with a newer checkout of the fork (without
`.git`) and record the new commit here.

---

## Debugging and testing

**Headless runs** are the main test loop. They need no display, so they work
over SSH, in CI and in Docker. The report at the end includes:

- how many firmware calls were unimplemented, by name;
- the number of bad memory accesses;
- the threads started;
- audio blocks per channel that actually contained sound;
- the guest frame rate.

`shot_NN.ppm` captures show how far the game got.

**Bring-up aids:**

| Tool                                | Use                                                              |
|-------------------------------------|------------------------------------------------------------------|
| `-DBOMBERMAN_TRACE=ON` (CMake)      | Record function entries, so crashes and bad accesses name the guest function and its callers |
| `BOMBERMAN_WATCH=0x08A00000`        | Name every function that writes that guest address               |
| `PSPRECOMP_TRACE_HLE=1`             | Log every firmware call, with arguments and result. Diff the logs of two platforms to find where they diverge |
| `PSPRECOMP_TRACE_IO=1`              | Log every file open and where it mapped on the host              |
| `PSPRECOMP_TRACE_SCHED=1`           | Log CPU handovers between guest threads                          |
| `PSPRECOMP_TRACE_GE=<frame>`        | Dump every primitive the GPU draws in that frame                 |

**Unit tests** cover the recompiler and runtime and live in `psprecomp/tests`:

```sh
cmake -S psprecomp -B build-tests -DPSPRECOMP_REAL_THREADS=ON
cmake --build build-tests -j && ctest --test-dir build-tests
```

## Troubleshooting

| Symptom                                           | Cause / fix                                                     |
|---------------------------------------------------|------------------------------------------------------------------|
| `cannot open …/boot.img -- run setup.sh`          | Run `setup.sh` (or `setup.cmd`), or pass the data directory as the first argument |
| `setup.cmd`: `'cmake' is not recognized`          | Run it from a Visual Studio Developer Command Prompt, or add CMake to `PATH` |
| Build runs out of memory or takes very long       | The generated C is large: use `-j2` or `-j4`, and build `Release` |
| Game is very slow                                 | You built `Debug`. Rebuild with `-DCMAKE_BUILD_TYPE=Release`     |
| Windows: `SDL3.dll was not found`                 | Keep `SDL3.dll` beside `bomberman.exe`                           |
| Android: black screen on first start              | The data is being unpacked; wait a few seconds. `adb logcat -s SDL/APP` shows progress |
| Android build: `NDK not configured`               | Install NDK `28.2.13676358` with the SDK Manager                 |

## Known issues

- **No opening movie.** MPEG playback (`scePsmf`/`sceMpeg`) is not
  implemented, so the game skips it.
- **World-map planets look tangled.** The cause isn't found yet: it isn't
  culling, skinning or texture mapping. Fog, stencil and colour masks are also
  not implemented, though nothing visibly depends on them so far.
- **Music streaming** isn't implemented: every track the game has used so far
  is loaded whole, which works. A game that streams would play silence.
- **Multiplayer** (ad hoc Wi-Fi) is not available. The game is told that
  networking is absent.
- **Windows** has only been run under Wine. Reports from real hardware are
  welcome.
- **Android** builds `arm64-v8a` only, and the APK is large because it carries
  the game data.

## Contributing

Issues and pull requests are welcome. Please:

- never attach or commit game files (ISOs, `data/`, `gen/`, APKs);
- fix runtime problems (firmware calls, GPU, threads) in the
  [psprecomp fork](https://github.com/rjovieira/psprecomp), with a test, then
  update the vendored copy here;
- include a `PSPRECOMP_TRACE_HLE=1` log or a headless report with bug reports.

## Legal

This project contains no code, art, audio or other data from Bomberman or from
Sony's firmware. The firmware behaviour is reimplemented from public
documentation. *Bomberman* is a trademark of Konami Digital Entertainment
(originally Hudson Soft). *PSP* and *Memory Stick Duo* are trademarks of Sony
Interactive Entertainment. This project is not affiliated with or endorsed by
either company. Use it only with a game you legally own.

## License and credits

- This repository: [MIT](LICENSE), except `third_party/at3_standalone/`.
- [at3_standalone](third_party/at3_standalone/README.md): FFmpeg's ATRAC3 and
  ATRAC3plus decoders (Maxim Poliakovski and other FFmpeg authors), as
  extracted by PPSSPP: **LGPL 2.1 or later**. Binaries link it statically; to
  meet the LGPL when you distribute them, also offer this repository's source
  (or the object files), so users can relink with a modified decoder.
- [psprecomp](https://github.com/sp00nznet/psprecomp) by sp00nznet and
  contributors: MIT.
- [SDL 3](https://libsdl.org): zlib licence. The Android Java glue in
  `android/app/src/main/java/org/libsdl/` is copied from SDL 3.4.22 and keeps
  its licence (`LICENSE.txt` there).
