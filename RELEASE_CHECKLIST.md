# Noxide v0.1 Release Checklist

## Quality
- [ ] `bin/build` passes
- [ ] `QT_QPA_PLATFORM=offscreen ./build/noxide_tests` passes
- [ ] `qmllint --unqualified disable src/Main.qml` passes
- [ ] Manual smoke: open/edit/save/find/replace/run Noxium file

## Docs
- [ ] README updated
- [ ] ROADMAP updated
- [ ] CHANGELOG updated
- [ ] VERSION updated

## Release
- [ ] Tag `v0.1.0`
- [ ] CI green
- [ ] Build/package artifacts
- [ ] Publish release notes
