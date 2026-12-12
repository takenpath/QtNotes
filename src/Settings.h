#pragma once

#include <QString>

// User preferences, persisted with QSettings.
namespace Settings {

struct Values {
    // appearance
    bool dark = true;                 // dark theme by default
    QString editorFont;               // "" = system monospace font
    int editorFontSize = 11;
    int previewFontSize = 12;
    // editor
    int viewMode = 1;                 // 0 = editor + preview, 1 = editor only (default), 2 = preview only
    bool wrap = true;
    int tabWidth = 4;
    int contentWidth = 760;           // centered text column in px, 0 = full width
    bool showTitle = true;            // note title above the text
    // saving
    bool autosave = false;
    int autosaveSeconds = 1;
    // general
    bool reopenLastVault = true;
    bool showNumbers = false;         // Ctrl+1..9 number badges in the file tree
};

Values load();
void save(const Values &v);

} // namespace Settings
