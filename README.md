# Noxide

**The official IDE for Noxium.**

Noxide is a focused, Noxium-only desktop IDE built with Qt 6 and QML. It’s designed to make writing `.nox` code fast, clear, and pleasant.

![Noxide screenshot](docs/screenshot.png)

## Highlights

- **Noxium-only workflow** — built specifically for `.nox` projects
- **Modern editor** — tabs, split view, autosave/recovery, session restore
- **Noxium language support** — syntax highlighting, interpolation, module/builtin awareness
- **LSP integration** — diagnostics, hover, definition, rename, formatting, symbols (`noxium lsp`)
- **Productive tooling** — command palette, fuzzy file navigation, outline/breadcrumbs
- **Built-in terminal** — PTY terminal panel for running commands
- **Tasks & run actions** — Noxium run/check/build/test workflows
- **Git basics** — status, diff, log, stage/commit helpers
- **Problems panel** — LSP diagnostics in one place

## Requirements

- Linux with Qt 6
- CMake + C++17 compiler
- Qt 6: Base, Declarative, QuickControls2, Tools
- [`noxium`](https://github.com/noxiumprogrammingcontact-ship-it) on `PATH` (for run/check/LSP)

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

## Project status

Noxide is an actively developed v0.1 IDE baseline focused on Noxium. See `CHANGELOG.md` and `ROADMAP.md`.

## License

MIT — see [`LICENSE`](LICENSE).
