# Noxide

Noxide is the official **Noxium-only** IDE (Qt6/QML).

Noxide is built for `.nox` files and the Noxium toolchain (`noxium run/check/build/test/fmt/lsp`).

## What it includes
- Tabbed editor + split view + session restore
- Project explorer (recursive, file ops, watcher)
- Fuzzy navigation (files/commands/line/symbols)
- Find/replace in file and across project (regex/case/whole-word, preview)
- Noxium-aware editing: syntax highlighting, interpolation highlighting, completions, outline/breadcrumbs
- LSP diagnostics integration (`noxium lsp`) + Problems panel
- Action registry with editable keybindings
- Run/check/build/test/manifest commands via `noxium`

## Build
```bash
bin/build
```

## Test
```bash
bin/test
QT_QPA_PLATFORM=offscreen ./build/noxide_tests
/usr/lib/qt6/bin/qmllint --unqualified disable src/Main.qml
```

## Install (local)
```bash
cmake --install build --prefix ~/.local
```

## Notes
Noxide is Noxium-first and evolving. See `ROADMAP.md` for completed/remaining work.
