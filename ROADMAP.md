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
   - Line numbers, auto-indent, bracket matching, word wrap toggle (Alt+Z), comment toggle (Ctrl+/), select-next-occurrence (Ctrl+D) done.
   - Full multi-cursor and code folding still pending.
7. Central action + editable keybinding system (done)
8. Breadcrumbs/outline/symbol sidebar (done)
9. LSP client using `noxium lsp` (done: diagnostics, completion, hover, definition, formatting, rename, document symbols; wired to Noxide actions)
10. Deep Noxium language support (partial: snippets, module-aware completion, interpolation awareness; signatures/semantic highlighting pending)
11. Upgraded syntax/text rendering (partial: interpolation highlight in strings; theme-aware tokens/embedded languages pending)
12. Problems panel/squiggles/build output parsing (partial: problems panel wired to LSP diagnostics; squiggles/build parsing pending)
13. Integrated PTY terminal (todo)
14. Task runner (todo)
15. Debugger/DAP (todo)
16. Git integration (todo)
17. Settings/themes UI + JSON/TOML config (todo)
18. Extension/plugin API (todo)
19. Performance/reliability (partial: autosave/recovery, large-file mode, atomic session saves, more tests done; async I/O/folding/multi-cursor/benchmarks pending)
20. Polish/distribution (todo)

Progress (this session): 1-5,7,8,9 committed; 6/10/11/12 partially implemented; 13-20 not started.
