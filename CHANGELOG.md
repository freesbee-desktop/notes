# Changelog

## Unreleased

- Build: built as C++20 (C++17 before), the standard Freesbee and its apps
  follow.

## 0.45.0

- New: first public release of Notes (`freesbee-notes`):
  - Two-column note-taking interface built on `Freesbee.UI` with light and dark themes.
  - Automatic atomic saving to plain `.md` files under `$XDG_DATA_HOME/freesbee-notes/` (`0700` directory, `0600` files).
  - Real-time search (`Ctrl+F`), pinned notes, duplicate, Markdown export (`Ctrl+E`), word/character stats, and Move to Trash.
  - Safe Markdown preview mode (`Ctrl+P`) with interactive checklists (`- [ ]` / `- [x]`) rendered without HTML parsing.
  - `--new` (`-n`) CLI flag and `.desktop` action for instant note creation, offline `--demo` mode, Brazilian Portuguese (`pt_BR`) translation, and `F1` Help documentation.
