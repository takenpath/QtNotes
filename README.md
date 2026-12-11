# QtNotes

A small, local-first markdown notebook in C++/Qt 6, inspired by Obsidian.
Your notes are plain `.md` files in a folder (the *vault*), so they work with git, rsync, or any other editor.

## Features

- 100% local: no network access, no account, no telemetry. Notes are plain `.md` files in a folder (the *vault*), so they work with git, rsync or any other editor.
- The app opens first; pick a vault from the button at the top of the sidebar (it shows the current vault, click it to list all your vaults, open a folder as a vault, or create a new one). The last vault is reopened on start.
- Folders: a sidebar tree where every folder stays visible; click a folder to expand it and make it the current folder (new notes/folders are created there)
- Tabbed markdown editor with syntax highlighting, live preview (split / editor-only / preview-only)
- `[[Wiki links]]` (also `[[Note|label]]` and `[[Note#heading]]`): click in the preview or Ctrl+click in the editor; missing notes are created
- Backlinks panel, quick switcher with fuzzy search, daily notes
- New notes start empty (the file name is the title)
- Asks to Save / Discard / Cancel before you close a note, switch vault or quit with unsaved changes; autosave is optional (File > Autosave, off by default)
- Dark theme by default, light theme in View > Theme

## Shortcuts

| Shortcut | Action |
|---|---|
| Ctrl+1 … 9 | At the vault root: enter the Nth **folder**. Inside a folder: open the Nth **note** |
| Ctrl+0 (or Backspace in the tree) | Go to the parent folder |
| Ctrl+Tab / Ctrl+Shift+Tab | Next / previous open note |
| Ctrl+Shift+O | Vaults menu (switch / open / create) |
| Ctrl+O | Quick switcher |
| Ctrl+N / Ctrl+Shift+N | New note / new folder (in the current folder) |
| Ctrl+D | Today's daily note |
| Ctrl+E | Cycle split / editor / preview |
| Ctrl+B | Show / hide sidebar |
| Ctrl+S | Save |
| Ctrl+W | Close tab |

## Build

Requires a C++17 compiler, CMake ≥ 3.16 and Qt 6 (Widgets).

```bash
# Debian/Ubuntu
sudo apt install build-essential cmake qt6-base-dev
# Fedora:  sudo dnf install cmake gcc-c++ qt6-qtbase-devel
# Arch:    sudo pacman -S cmake qt6-base
# macOS:   brew install cmake qt

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/qtnotes            # or: ./build/qtnotes /path/to/vault
```

On macOS add `-DCMAKE_PREFIX_PATH="$(brew --prefix qt)"` to the configure step.

## VS Code

Open the folder and accept the recommended extensions (CMake Tools + clangd).
Pick a kit, then Configure / Build / Run from the status bar.

## Layout

```
src/Vault.*                 note index, wiki-link resolution, backlinks
src/MarkdownHighlighter.*   editor syntax highlighting
src/Navigator.*             sidebar folder tree with numbered entries
src/NoteView.*              editor + preview for one note, autosave
src/MainWindow.*            tabs, docks, menus, quick switcher, theme
```

## Ideas / roadmap

- Graph view of links between notes
- Full-text search across the vault
- Rename / move / delete notes and folders (updating links)
- Tags pane, outline pane, image embeds (`![[image.png]]`)
- Detect external changes to files that are already open
