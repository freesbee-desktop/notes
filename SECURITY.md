# Security

## Reporting a problem

Please do not report security problems in public issues or pull requests.
Write to **security@freesbee.dev** instead, with what you found, how to
reproduce it, and the Notes version or commit. You will get an answer within
a week. Once a fix is out, the problem is described in the release notes, with
credit to you if you want it.

Freesbee is a one-person project for now: there is no bug bounty.

## Supported versions

Only the latest release, and the `main` branch, get security fixes.

## Threat model and boundaries

`freesbee-notes` runs as an unprivileged user application storing personal
notes locally with no network access and no shell execution.

- **Private local storage:** notes are stored under
  `$XDG_DATA_HOME/freesbee-notes/` in a `0700` directory, written atomically
  with `QSaveFile`, and locked to `0600` file permissions so other local users
  on a multi-user system cannot read them.
- **Strict filename validation and symlink refusal:** note IDs are restricted
  to `[A-Za-z0-9._-]` ending in `.md` (rejecting slashes, `..`, and hidden
  names). `NoteStore` ignores symbolic links when loading and refuses to
  overwrite, export to, or delete symlinks or non-regular files.
- **No HTML or rich-text injection:** both the editor and the formatted
  Markdown preview render exclusively with `Text.PlainText` /
  `TextEdit.PlainText` via a structured C++ block parser. Pasting arbitrary
  HTML, scripts, or remote `<img>` tags never triggers markup parsing or
  network requests.
- **Bounded file reads:** individual note files are capped at 4 MiB and
  directory loading is capped at 5,000 files. `--demo` writes nothing to disk.
- **External links:** `freesbee-notes` makes no network requests of its own.
  The About dialog opens links strictly over `https://` with a non-empty host,
  no embedded credentials, and no control characters.
