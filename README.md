# PrismEngine 🌟

PrismEngine is a lightweight, cross-platform 2D game engine built in C++17, designed with a modular platform abstraction layer (supporting SDL3 on desktop, and extensible to embedded/retro targets like Nintendo 3DS via DevkitPro).

## Features

- **Core Engine & Scene Graph**: Hierarchical Node tree with local/global position and scale transforms.
- **2D Renderer**: Textured sprites, primitive drawing (`DrawRect`), color tinting, and camera offset support.
- **Input System**: Action mapping (`BindAction`), axis tracking, and pointer/mouse state support.
- **Synthesized Audio Engine**: Real-time multi-voice audio mixer with procedural waveform/sound clip generation.
- **Physics & Collisions**: Axis-Aligned Bounding Box (AABB) intersection testing.
- **Particle Systems**: Dynamic particle emitter node with velocity, lifespan, and color fading.
- **Desktop Platform Backend**: Fully integrated with SDL3 for windowing, hardware-accelerated rendering, and audio streaming.

---

## Building the Project

PrismEngine provides **CMakePresets** and a dedicated build script (`build.bat`) that correctly locates standard system CMake (bypassing DevkitPro toolchains when doing normal desktop builds).

### Using `build.bat` (Recommended on Windows)

To build the release version and automatically launch the sandbox arcade game:
```cmd
build.bat
```

To build the debug version:
```cmd
build.bat debug
```

### Using CMake Presets manually
```cmd
cmake --preset default
cmake --build --preset default
```

---

## Project Structure

- `Core/`: Engine core subsystems (`Engine`, `Graphics`, `Audio`, `Input`, `Scene`, `Platform`).
- `Platforms/`: Platform backend implementations (`Desktop/` using SDL3).
- `Sandbox/`: Demo arcade game ("Prism Collector") demonstrating engine capabilities.
- `CMakePresets.json`: Standardized configure and build presets.
- `build.bat`: Helper batch script for normal desktop building.
