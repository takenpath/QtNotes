# QtNotes

A small, local-first markdown notebook in C++/Qt 6, inspired by Obsidian.
Your notes are plain `.md` files in a folder (the *vault*), so they work with git, rsync, or any other editor.

## Features

- 100% local: no network access, no account, no telemetry. Notes are plain `.md` files in a folder (the *vault*), so they work with git, rsync or any other editor.
- The app opens first. The button at the top of the sidebar shows the current vault; click it to switch vaults. Two clearly separate actions:
  - **Create new vault**: pick a name and a location, QtNotes makes a new empty folder
  - **Open existing folder**: use a folder you already have as a vault
- Sidebar tree where every folder stays visible; folders are bold, notes are dimmer. Click a folder to open/close it and make it the current folder (new notes/folders are created there). The tree never jumps or scrolls when you click.
- Right-click a note or folder: Open in new tab, Rename, Make a copy, Pin to top (pinned items stay at the top of their folder), Delete (moves to the trash when the system has one). Renaming a note also updates `[[links]]` to it in other notes.
- Icon strip on the left edge (like Obsidian's ribbon): collapse/expand the sidebar (Ctrl+B), new note, new folder, quick switcher. Icons are drawn by the app so they are always bright enough in both themes.
- Tabbed markdown editor with syntax highlighting. Text sits in a centered column (width configurable) with the note title above it; editing the title renames the note. The live preview is **off by default** (Ctrl+E turns it on)
- `[[Wiki links]]` (also `[[Note|label]]` and `[[Note#heading]]`): click in the preview or Ctrl+click in the editor; missing notes are created
- Backlinks panel, quick switcher with fuzzy search
- New notes start empty (the file name is the title)
- Asks to Save / Discard / Cancel before you close a note, switch vault or quit with unsaved changes; autosave is optional
- Dark theme by default, light theme available

## Preferences (Ctrl+,)

Theme, editor font and size, preview font size, default layout (editor only / editor + preview / preview only), line wrapping, tab width, text column width (or full width), note title on/off, autosave (+ delay), reopen last vault on start, and number badges in the file tree.

## Shortcuts

| Shortcut | Action |
|---|---|
| Ctrl+1 … 9 | At the vault root: enter the Nth **folder**. Inside a folder: open the Nth **note** (turn on number badges in Preferences to see them) |
| Ctrl+0 (or Backspace in the tree) | Go to the parent folder |
| Ctrl+Tab / Ctrl+Shift+Tab | Next / previous open note |
| Ctrl+Shift+O | Switch vault |
| Ctrl+O | Quick switcher |
| Ctrl+N / Ctrl+Shift+N | New note / new folder (in the current folder) |
| Ctrl+E | Cycle editor / editor + preview / preview |
| Ctrl+B | Collapse / expand the sidebar |
| Ctrl+S | Save |
| Ctrl+W | Close tab |
| Ctrl+, | Preferences |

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

## Windows (.exe)

1. Install Qt 6 with the Qt Online Installer: pick the **MinGW 64-bit** kit plus *Qt > Developer and Designer Tools* (CMake, Ninja, MinGW).
2. Open the *Qt 6.x (MinGW 64-bit)* command prompt from the Start menu, then:
   ```bat
   cd path\to\qtnotes
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build build
   cd build
   windeployqt --release --no-translations qtnotes.exe
   ```
3. The `build` folder now has `qtnotes.exe` plus the Qt DLLs and `platforms\`. Zip those files to share the app (the exe does not run without the DLLs next to it).

## VS Code

Open the folder and accept the recommended extensions (CMake Tools + clangd).
Pick a kit, then Configure / Build / Run from the status bar.

## Layout

```
src/Vault.*                 note index, wiki-link resolution, backlinks
src/MarkdownHighlighter.*   editor syntax highlighting
src/Navigator.*             sidebar folder tree, pins, right-click menu
src/Icons.*                 icons painted in code
src/Settings.*              user preferences (QSettings)
src/PreferencesDialog.*     preferences window
src/NoteView.*              editor + preview for one note, autosave
src/MainWindow.*            tabs, docks, menus, quick switcher, theme
```

## Ideas / roadmap

- Graph view of links between notes
- Full-text search across the vault
- Rename / move / delete notes and folders (updating links)
- Tags pane, outline pane, image embeds (`![[image.png]]`)
- Detect external changes to files that are already open
