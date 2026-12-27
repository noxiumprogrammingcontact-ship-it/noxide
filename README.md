# Noxide

Noxide is the official **Noxium-only** IDE, built with Qt 6 / QML.

It’s designed for `.nox` development with the Noxium toolchain (`noxium run/check/build/test/fmt/lsp`).

## Features

- Noxium-only project workflow (`.nox` files)
- Editor with tabs, split view, autosave/recovery, session restore
- Syntax highlighting (Noxium keywords/modules/builtins + string interpolation)
- LSP integration via `noxium lsp` (diagnostics, hover, definition, rename, formatting, symbols)
- Problems panel, output panel, integrated PTY terminal
- Command palette / fuzzy file navigation / outline & breadcrumbs
- Task runner + Noxium run/check/build/test actions
- Git basics (status/diff/log/stage/commit helpers)
- Plugin manifest loader (`~/.config/noxide/plugins`)

## Requirements

- Linux (Qt 6)
- CMake + C++17 compiler
- Qt 6 modules: Base, Declarative, QuickControls2, Tools
- `noxium` installed and available on `PATH`

## Build

```bash
bin/build
```

## Run

```bash
./build/noxide path/to/file.nox
```

## Install (local)

```bash
cmake --install build --prefix ~/.local
```

## Test

```bash
QT_QPA_PLATFORM=offscreen ./build/noxide_tests
/usr/lib/qt6/bin/qmllint --unqualified disable src/Main.qml
```

## Noxium

Noxide is intentionally Noxium-only. For the language/toolchain, see the Noxium project.

## License

MIT (see `LICENSE`).
