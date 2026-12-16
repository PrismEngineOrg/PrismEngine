# PrismEngine

PrismEngine is a C++ game engine and project template. Start a game from the
template, write it in `src/`, and use the `prism` CLI to build for a platform.

## Create a game

Install the CLI with Cargo:

```sh
cargo install prismengine-cli
```

Create a project, enter its directory, and build it:

```sh
prism init game_name
cd game_name
prism build [platform]
```

Use the platform name supported by your project and installed toolchain in
place of `[platform]`. See the [documentation website](./docs/docs/intro.md) for
the engine guides and platform setup.
