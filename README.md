# Notes

Quick local Markdown notes with automatic saving for the [Freesbee](https://github.com/freesbee-desktop/freesbee) desktop.

![Notes screenshot](docs/screenshots/notes.png)

## Features

- **Automatic saving:** notes are saved atomically as plain `.md` files in `~/.local/share/freesbee-notes/` (`0700` directory, `0600` files) — no manual Save step, easy to back up with ZFS snapshots or git.
- **Clean two-column workspace:** instant search (`Ctrl+F`), pinned notes at the top, relative timestamps, word and character counts, duplicate, export to Markdown (`Ctrl+E`), and Move to Trash (Files can put a note back).
- **Safe Markdown preview & interactive checklists:** toggle **Edit / Preview** (`Ctrl+P`) to view headings, lists, code blocks, and clickable checkboxes (`- [ ]` / `- [x]`) without HTML rendering.
- **Quick new note CLI:** launch `freesbee-notes --new` (or `freesbee-notes --new "Title"`) from a terminal, desktop action, or global shortcut.
- **Desktop integration:** built on `Freesbee.UI`, follows light and dark themes, ships with `pt_BR` translations, and opens integrated `F1` Help documentation.

## Building

### FreeBSD 15

```sh
pkg install cmake ninja git pkgconf qt6-base qt6-declarative qt6-tools
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

To build against local checkouts of Freesbee and Mahina:

```sh
cmake -B build -G Ninja \
  -DFETCHCONTENT_SOURCE_DIR_FREESBEE=/path/to/freesbee \
  -DFETCHCONTENT_SOURCE_DIR_MAHINA=/path/to/mahina
cmake --build build
```

## Usage

```sh
./build/freesbee-notes                     # Open your notes
./build/freesbee-notes --new               # Open straight into a new note
./build/freesbee-notes --new "Ideas"       # New note with an initial heading
./build/freesbee-notes --demo --preview    # Offline sample notes in preview mode
```

## Shortcuts

- `Ctrl+N` — New note
- `Ctrl+F` — Search notes
- `Ctrl+P` — Toggle Edit / Preview
- `Ctrl+Shift+L` — Insert checklist item
- `Ctrl+Shift+P` — Pin or unpin note
- `Ctrl+E` — Export Markdown
- `F1` — Open Help
- `Ctrl+Q` — Quit

## Changelog

See [CHANGELOG.md](CHANGELOG.md).

## Security

> [!IMPORTANT]
> Please do not report security problems in public issues: email
> security@freesbee.dev instead. See [SECURITY.md](SECURITY.md).

## License

BSD-2-Clause. See [LICENSE](LICENSE).
