# Noxide

Noxide is the official **Noxium-only** IDE (Qt6/QML).

It is built for `.nox` files and the Noxium toolchain (`noxium run/check/build/test/fmt/lsp`).

## Quick start

1. Install/build Noxium and make sure `noxium` is on `PATH`.
2. Build Noxide:

```bash
bin/build
cmake --install build --prefix ~/.local
```

3. Launch:

```bash
noxide path/to/file.nox
```

## Features

- Noxium-only editor (`.nox` files)
- Tabs, split view, session restore, autosave/recovery
- Syntax highlighting + `{expr}` interpolation highlighting
- LSP diagnostics, hover/definition/rename/formatting/symbols (via `noxium lsp`)
- Problems panel, outline, breadcrumbs, fuzzy navigation
- Integrated PTY terminal and Noxium task runner
- Git commands (status/diff/log/stage/commit helpers)
- Plugin manifest loader (`~/.config/noxide/plugins`)

## Test

```bash
bin/test
QT_QPA_PLATFORM=offscreen ./build/noxide_tests
/usr/lib/qt6/bin/qmllint --unqualified disable src/Main.qml
```

## Notes

Noxide intentionally supports Noxium only.
