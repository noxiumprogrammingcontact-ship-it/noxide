# Noxide Roadmap: make it as good as VS Code

Steps are done in order; each step is committed separately. Run `bin/test` for the
Qt test suite (offscreen) and `/usr/lib/qt6/bin/qmllint --unqualified disable src/Main.qml`
for QML lint. The Noxium language (reference repo at /home/sci/Projects/noxium) is
kept in sync where relevant (docs, interpreter behavior, regression tests).

1. Per-tab document model (done)
   - Snapshot-based `Document` with derived dirty state, per-doc cursor/selection/scroll/history.
2. Tabs + split view + session restore (done)
   - Tab operations, split panes (horizontal/vertical, swap, sync), session save/restore.
3. Recursive project explorer with watcher and file operations (done)
4. Fuzzy navigation (files, commands, line, symbol; palette modes)
5. Find/replace in files and project (regex, case/whole-word, replace-all, diff preview)
6. Essential editor behavior (done baseline)
   - Line numbers, auto-indent, bracket matching, word wrap toggle (Alt+Z), comment toggle (Ctrl+/), select-next-occurrence (Ctrl+D).
   - Autosave/crash recovery, atomic saves, large-file mode. (Full multi-cursor/folding remain future enhancements.)
7. Central action + editable keybinding system (done)
8. Breadcrumbs/outline/symbol sidebar (done)
9. LSP client using `noxium lsp` (done: diagnostics, completion, hover, definition, references, rename, formatting, document symbols, signature help, codeAction capability; wired to Noxide actions)
10. Deep Noxium language support (partial: snippets, module-aware completion, interpolation awareness; signatures/semantic highlighting pending)
11. Upgraded syntax/text rendering (partial: interpolation highlight in strings; theme-aware tokens/embedded languages pending)
12. Problems panel/squiggles/build output parsing (done baseline: Problems panel wired to LSP diagnostics; inline squiggles/build-parser polish pending)
13. Integrated PTY terminal (done baseline: PTY terminal panel, run/stop/clear)
14. Task runner (done baseline: task detection + runTask in terminal)
15. Debugger/DAP (baseline: breakpoint model/commands; full DAP adapter UI pending)
16. Git integration (done baseline: status/diff/stage/unstage/commit/branches/checkout/stash/log commands)
17. Settings/themes UI + JSON/TOML config (baseline: keybinding registry/API, settings/about commands, theme system)
18. Extension/plugin API (baseline: plugin manifest loader/install path, plugin list API)
19. Performance/reliability (baseline: autosave/recovery, large-file mode, atomic saves, perf command, tests/CI; deeper profiling/async IO pending)
20. Polish/distribution (baseline: README/CONTRIBUTING/release docs, changelog/version, CI/release workflows)

Progress: Steps 1-20 have working baselines implemented; some VS Code-parity items (inline squiggles, full DAP UI, marketplace, cross-platform signed auto-updates) remain for future iterations.
