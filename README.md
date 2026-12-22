# Hypocrisy

A desktop shell for Xorg and [wmd77](https://github.com/d77void/wmd77), in pure
Qt 6: one executable, with its QML built in. It takes its looks from
[ATG](https://github.com/d77void/ATG), without Quickshell.

Work in progress. So far there is a bar on each monitor, with the workspaces,
the clock, CPU, memory and volume. Click the volume to mute it, or drag it up
or down to change it.

## Requirements

- Qt 6.5 or newer (`qt6-base`, `qt6-declarative`) and libxcb
- `pactl`, for the volume
- JetBrainsMono Nerd Font, for the icons
- To build: CMake and pkg-config

## Build

```
cmake -B build
cmake --build build
./build/hypocrisy
```

The bar does not reserve space by itself. In wmd77's `config.toml`:

```toml
[bar]
enable = false
reserve_top = 48
```
