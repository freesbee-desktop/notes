# Notes

Notes is a fast, local Markdown note-taking app for the Freesbee desktop.

## Writing Notes

- Notes are saved automatically to `~/.local/share/freesbee-notes/` as plain `.md` files — there is no manual Save step.
- The first line of a note becomes its title in the sidebar; the second line becomes its preview.
- Pin important notes (`Pin` button or `Ctrl+Shift+P`) to keep them at the top of the list.
- Search across titles and note bodies in real time with `Ctrl+F`.
- A note you leave empty is removed. **Move to Trash** sends a note to the
  Trash, where Files can put it back.

## Markdown & Checklists

- Use `#` for headings, `- ` for bullet lists, `` ``` `` for code blocks, and `- [ ] ` for checklists (`Ctrl+Shift+L` inserts a checklist item at the cursor).
- Switch to **Preview** (`Ctrl+P`) to read formatted Markdown and click checkboxes directly to mark tasks done.

## Quick Creation

Run `freesbee-notes --new` (or `freesbee-notes --new "Meeting notes"`) from a terminal or global shortcut to open Notes straight into a new note.
If Notes is already open, the new note opens in that window.

## Keyboard Shortcuts

| Shortcut | Action |
| --- | --- |
| `Ctrl+N` | New note |
| `Ctrl+F` | Search notes |
| `Ctrl+P` | Toggle Edit / Preview |
| `Ctrl+Shift+L` | Insert checklist item |
| `Ctrl+Shift+P` | Pin or unpin note |
| `Ctrl+E` | Export Markdown |
| `F1` | Open Help |
| `Ctrl+Q` | Quit |
