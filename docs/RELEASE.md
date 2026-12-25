# Release process

1. Update `VERSION` and `CHANGELOG.md`.
2. Run `bin/build` and `QT_QPA_PLATFORM=offscreen ./build/noxide_tests`.
3. Run `qmllint --unqualified disable src/Main.qml`.
4. Commit and tag: `git tag v0.1.x`.
5. Push tag to trigger release workflow.
6. Publish signed packages/artifacts for Linux/macOS/Windows (CI/signing infrastructure required).
