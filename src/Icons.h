#pragma once

#include <QColor>
#include <QIcon>

// Small vector-style icons painted in code, so they are always visible in the
// current theme (they don't depend on the system icon theme).
namespace Icons {

QIcon folder(const QColor &color);
QIcon file(const QColor &color);
QIcon sidebar(const QColor &color);
QIcon newNote(const QColor &color);
QIcon newFolder(const QColor &color);
QIcon search(const QColor &color);
QIcon pin(const QColor &color);

} // namespace Icons
