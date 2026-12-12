#include "Settings.h"

#include <QSettings>

namespace Settings {

Values load()
{
    QSettings s;
    Values v;
    v.dark = s.value(QStringLiteral("dark"), v.dark).toBool();
    v.editorFont = s.value(QStringLiteral("editorFont"), v.editorFont).toString();
    v.editorFontSize = s.value(QStringLiteral("editorFontSize"), v.editorFontSize).toInt();
    v.previewFontSize = s.value(QStringLiteral("previewFontSize"), v.previewFontSize).toInt();
    v.viewMode = s.value(QStringLiteral("viewMode"), v.viewMode).toInt();
    v.wrap = s.value(QStringLiteral("wrap"), v.wrap).toBool();
    v.tabWidth = s.value(QStringLiteral("tabWidth"), v.tabWidth).toInt();
    v.contentWidth = s.value(QStringLiteral("contentWidth"), v.contentWidth).toInt();
    v.showTitle = s.value(QStringLiteral("showTitle"), v.showTitle).toBool();
    v.autosave = s.value(QStringLiteral("autosave"), v.autosave).toBool();
    v.autosaveSeconds = s.value(QStringLiteral("autosaveSeconds"), v.autosaveSeconds).toInt();
    v.reopenLastVault = s.value(QStringLiteral("reopenLastVault"), v.reopenLastVault).toBool();
    v.showNumbers = s.value(QStringLiteral("showNumbers"), v.showNumbers).toBool();
    return v;
}

void save(const Values &v)
{
    QSettings s;
    s.setValue(QStringLiteral("dark"), v.dark);
    s.setValue(QStringLiteral("editorFont"), v.editorFont);
    s.setValue(QStringLiteral("editorFontSize"), v.editorFontSize);
    s.setValue(QStringLiteral("previewFontSize"), v.previewFontSize);
    s.setValue(QStringLiteral("viewMode"), v.viewMode);
    s.setValue(QStringLiteral("wrap"), v.wrap);
    s.setValue(QStringLiteral("tabWidth"), v.tabWidth);
    s.setValue(QStringLiteral("contentWidth"), v.contentWidth);
    s.setValue(QStringLiteral("showTitle"), v.showTitle);
    s.setValue(QStringLiteral("autosave"), v.autosave);
    s.setValue(QStringLiteral("autosaveSeconds"), v.autosaveSeconds);
    s.setValue(QStringLiteral("reopenLastVault"), v.reopenLastVault);
    s.setValue(QStringLiteral("showNumbers"), v.showNumbers);
}

} // namespace Settings
