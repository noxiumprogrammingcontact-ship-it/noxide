# Contributing to Noxide

- Build: `bin/build`
- Test: `QT_QPA_PLATFORM=offscreen ./build/noxide_tests`
- Lint QML: `/usr/lib/qt6/bin/qmllint --unqualified disable src/Main.qml`
- Install locally: `cmake --install build --prefix ~/.local`

## Plugins
Place plugin folders in `~/.config/noxide/plugins/<name>/` with a `plugin.json`:

```json
{
  "id": "example.hello",
  "name": "Hello Plugin",
  "version": "0.1.0",
  "description": "Example plugin"
}
```

## Releases
- Update `VERSION` and `CHANGELOG.md`
- Run tests
- Tag `vX.Y.Z`
