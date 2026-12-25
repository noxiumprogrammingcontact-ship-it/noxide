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
6. Essential editor behavior
   - Line numbers, auto-indent, bracket matching, word wrap (done),
     comment toggle (done), folding and multi-cursor (in progress)
7. Central action + editable keybinding system (done: `ActionRegistry`)
8. Breadcrumbs/outline/symbol sidebar (todo)
9. LSP client using `noxium lsp` (in progress)
10. Deep Noxium language support (`noxium check`, snippets, module-aware completion, signatures, semantic highlighting)
11. Upgraded syntax/text rendering (theme-aware tokens, embedded languages)
12. Problems panel/squiggles/build output parsing
13. Integrated PTY terminal
14. Task runner
15. Debugger/DAP
16. Git integration
17. Settings/themes UI + JSON/TOML config
18. Extension/plugin API
19. Performance/reliability (async I/O, large files, autosave/crash recovery, benchmarks, Qt tests)
20. Polish/distribution (onboarding, docs, packaging, auto-update, crash reporting, CI releases, accessibility)

Progress: steps 1-5, 7 are committed. Step 6: line numbers, auto-indent, bracket
matching, word wrap, comment toggle done; folding and multi-cursor pending.
Step 9: LSP client files added, Backend integration pending.
