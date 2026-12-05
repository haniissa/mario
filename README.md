# Mario Game (C++ / SDL2 / Vulkan)

Small Super Mario Bros. 3-style platformer written in C++17. It renders a 400x224 game framebuffer (SDL2), with an optional Vulkan presenter path (`--vulkan`).

## Demo

<video src="mario.mp4" controls width="900"></video>

If the video doesn't render in your viewer, open [mario.mp4](mario.mp4) directly.

## Features

- Tile-based levels (`assets/levels/*.lvl`)
- Player movement, jumping, running, and Fire Mario fireball
- Enemies, pickups, effects, HUD, and audio
- Resizable window with letterboxing (pixel grid preserved)
- Optional Vulkan presentation via `vk-bootstrap`

## Build

Requires CMake, a C++17 compiler, and development packages for SDL2, SDL2_image, SDL2_mixer, Imath, fmt, Vulkan, and `glslangValidator`.

```bash
# Or 
cmake -G Ninja -B build -S ./  -D PROJECT_NAME="mario" -D CMAKE_PREFIX_PATH="C:/msys64/mingw64"
cmake --build build -j 4  --verbose --config Release
```

The executable is produced in `build/bin/`.

## Run

```bash
./build/bin/mar
```

Common options:

```bash
./build/bin/mar --level assets/levels/grass-1-1.lvl
./build/bin/mar --scale 3
./build/bin/mar --fullscreen
./build/bin/mar --vulkan
./build/bin/mar --mute
```

## Controls

- `Arrows` / `WASD`: move
- `Space` / `K` / `Z`: jump (hold for higher jump)
- `Shift` / `L` / `X`: run
- `F` / `J` / `Ctrl`: throw fireball (Fire Mario)
- `P` / `Enter`: pause
- `M`: mute/unmute
- `F11`: toggle fullscreen
- `F1`: toggle collision debug overlay
- `Esc`: quit

## Project Layout

- `src/` - game code (`core/`, `game/`, `gfx/`, `world/`, `entity/`)
- `assets/` - sprites, tilesets, audio, and level data
- `shaders/` - Vulkan presentation shaders
- `external/vk-bootstrap/` - vendored Vulkan bootstrap helper
