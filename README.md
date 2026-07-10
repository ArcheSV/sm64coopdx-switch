<p align="center">
  <img src="textures/segment2/custom_coopdx_logo.rgba32.png" alt="SM64CoopDX Switch logo" width="480">
</p>

# SM64CoopDX Switch

An unofficial Nintendo Switch homebrew port of [SM64CoopDX](https://github.com/coop-deluxe/sm64coopdx), based on the SM64CoopDX v1.5.1 source release.

Please support the original project at [coop-deluxe/sm64coopdx](https://github.com/coop-deluxe/sm64coopdx).

> **This is homebrew software.** It requires a Nintendo Switch capable of running custom firmware (e.g. Atmosphère) with the Homebrew Menu installed. It does not run on stock, unmodified consoles.

## Project Status

Check the [Google Sheet](https://docs.google.com/spreadsheets/d/1YaiafAqSgTaHw_5dCs3h-aoPy95M5a99FmsdB9xOL1o/edit?usp=sharing) to see what's been done and what still needs to be done 

## Legal Notice

This repository does not include a Super Mario 64 ROM, extracted game assets, Nintendo code, or Nintendo-owned data. You must provide your own legally obtained compatible US ROM.

## Requirements

- A Nintendo Switch running custom firmware (Atmosphère recommended) with the Homebrew Menu.
- A legally obtained **US version** Super Mario 64 ROM in **big-endian (.z64)** format, named `baserom.us.z64`:

Your ROM MUST be baserom.us.**z64**, basically in big endian format, and it must be named exactly like that; otherwise, **IT WILL NOT WORK**.
## Installation

1. Download the latest release archive from the [Releases](../../releases) page.
2. Extract it at the root of your Switch SD card:

```text
sdmc:/switch/sm64coopdx-switch/
├── sm64coopdx-switch.nro
├── baserom.us.z64 <- The ROM that YOU have
├── mods/
├── palettes/
└── lang/
    ├── English.ini
    └── ...
```

3. Copy your `baserom.us.z64` into that folder
4. Launch **SM64CoopDX Switch** from the Homebrew Menu.

## Building From Source

The Switch target is built with devkitPro and requires a source-built static Lua 5.3.6 library. The build does not download a ROM, Lua, or Switch SDK dependencies automatically.

### Prerequisites

- Git and make.
- devkitPro with devkitA64 and libnx.
- Switch port libraries: SDL2, Mesa/OpenGL ES, GLAD, and libdrm Nouveau.
- A compatible legally obtained US ROM named `baserom.us.z64` in the repository root (see [Requirements](#requirements)).
- Lua 5.3.6 built for AArch64/newlib (see below).

On a devkitPro MSYS2 shell, install the required toolchain and port libraries:

```sh
dkp-pacman -S devkitA64 libnx switch-sdl2 switch-mesa switch-glad switch-libdrm_nouveau
```

### Building Lua 5.3.6 for the Switch

Download and extract the [Lua 5.3.6 source](https://www.lua.org/ftp/lua-5.3.6.tar.gz), then build a static library with the devkitA64 toolchain:

```sh
cd lua-5.3.6
make generic CC=aarch64-none-elf-gcc AR="aarch64-none-elf-ar rcu" RANLIB=aarch64-none-elf-ranlib CFLAGS="-O2 -march=armv8-a -mtune=cortex-a57 -fPIC -ffunction-sections -DLUA_USE_C89"
```

After building, the Lua source root must contain:

```text
./src/lua.h
./src/lauxlib.h
./src/liblua.a
```

### Build Command

Set `SWITCH_LUA_ROOT` to the root of your AArch64/newlib Lua 5.3.6 build, then run:

```sh
make -j4 TARGET_SWITCH=1 VERSION=us SWITCH_LUA_ROOT=/path/to/lua-5.3.6
```

The generated homebrew executable is:

```text
build/us_switch/sm64coopdx-switch.nro
```

## Debug Logs

The runtime log is written to:

```text
sdmc:/switch/sm64coopdx-switch/logs/sm64coopdx-switch.log
```

If OpenGL ES rejects a generated shader, the port also writes the failing source to:

```text
sdmc:/switch/sm64coopdx-switch/logs/failed-shader.glsl
```

Include both files when reporting a Switch-specific startup or graphics issue.

## License

The Switch-specific port code in this repository is provided as-is for the homebrew community. The underlying SM64CoopDX and sm64 decompilation code follow the licensing terms of their respective upstream projects. No Nintendo-owned code or assets are distributed.

## Credits

- [Coop Deluxe](https://github.com/coop-deluxe) for SM64CoopDX.
- The devkitPro, libnx, SDL2, Mesa, and Switch homebrew communities.

## Upstream

- Original project: [coop-deluxe/sm64coopdx](https://github.com/coop-deluxe/sm64coopdx)
- Wiki: [SM64CoopDX Wiki](https://github.com/coop-deluxe/sm64coopdx/wiki)