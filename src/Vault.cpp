#include "Vault.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>

Vault::Vault(QObject *parent) : QObject(parent) {}

void Vault::setRoot(const QString &dir)
{
    m_root = dir.isEmpty() ? QString() : QDir(dir).absolutePath();
    rescan();
}

QString Vault::titleOf(const QString &path)
{
    return QFileInfo(path).completeBaseName();
}

QStringList Vault::extractLinks(const QString &text)
{
    static const QRegularExpression re(
        QStringLiteral(R"RE(\[\[([^\]\|#]+)(?:#[^\]\|]*)?(?:\|[^\]]*)?\]\])RE"));
    QStringList out;
    auto it = re.globalMatch(text);
    while (it.hasNext())
        out << it.next().captured(1).trimmed().section('/', -1).toLower();
    return out;
}

void Vault::index(const QString &path)
{
    const QString key = titleOf(path).toLower();
    if (!m_byName.contains(key) || m_byName.value(key) == path)
        m_byName.insert(key, path);

    QStringList links;
    QFile f(path);
    if (f.open(QIODevice::ReadOnly))
        links = extractLinks(QString::fromUtf8(f.readAll()));
    m_links.insert(path, links);
}

void Vault::rescan()
{
    m_byName.clear();
    m_links.clear();
    if (!m_root.isEmpty()) {
        QDirIterator it(m_root, {QStringLiteral("*.md")}, QDir::Files,
                        QDirIterator::Subdirectories);
        while (it.hasNext())
            index(it.next());
    }
    emit indexChanged();
}

void Vault::updateFile(const QString &path)
{
    index(path);
    emit indexChanged();
}

QStringList Vault::allNotes() const
{
    QStringList notes = m_links.keys();
    notes.sort(Qt::CaseInsensitive);
    return notes;
}

QString Vault::resolve(const QString &linkName) const
{
    return m_byName.value(linkName.trimmed().section('/', -1).toLower());
}

QStringList Vault::backlinksFor(const QString &path) const
{
    const QString name = titleOf(path).toLower();
    QStringList result;
    for (auto it = m_links.cbegin(); it != m_links.cend(); ++it) {
        if (it.key() != path && it.value().contains(name))
            result << it.key();
    }
    result.sort(Qt::CaseInsensitive);
    return result;
}

QString Vault::sanitizeName(const QString &name)
{
    static const QRegularExpression bad(QStringLiteral(R"RE([\\/:*?"<>|])RE"));
    QString clean = name.trimmed();
    clean.replace(bad, QStringLiteral("-"));
    while (clean.startsWith(QLatin1Char('.')))
        clean.remove(0, 1);
    return clean;
}

QString Vault::createFolder(const QString &name, const QString &dir)
{
    const QString clean = sanitizeName(name);
    if (clean.isEmpty() || m_root.isEmpty())
        return {};
    const QString path = QDir(dir.isEmpty() ? m_root : dir).filePath(clean);
    return QDir().mkpath(path) ? path : QString();
}

QString Vault::createNote(const QString &name, const QString &dir)
{
    const QString clean = sanitizeName(name);
    if (clean.isEmpty() || m_root.isEmpty())
        return {};

    const QString path = QDir(dir.isEmpty() ? m_root : dir).filePath(clean + QStringLiteral(".md"));
    if (!QFileInfo::exists(path)) {
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly))
            return {};
        f.close();                        // empty file: the title is the file name
    }
    index(path);
    emit indexChanged();
    return path;
}

QString Vault::relativePath(const QString &path) const
{
    return QDir(m_root).relativeFilePath(path);
}

QStringList Vault::rewriteLinks(const QString &oldName, const QString &newName,
                                const QStringList &skipPaths, const QString &excludePath)
{
    QStringList changed;
    const QString key = oldName.toLower();
    // [[old]], [[folder/old]], [[old#heading]], [[old|label]]
    const QRegularExpression re(
        QString(R"RE(\[\[(\s*(?:[^\]\|#/]*/)*)%1(\s*(?:#[^\]\|]*)?(?:\|[^\]]*)?)\]\])RE")
            .arg(QRegularExpression::escape(oldName)),
        QRegularExpression::CaseInsensitiveOption);

    for (auto it = m_links.cbegin(); it != m_links.cend(); ++it) {
        const QString &path = it.key();
        if (path == excludePath || skipPaths.contains(path) || !it.value().contains(key))
            continue;
        QFile in(path);
        if (!in.open(QIODevice::ReadOnly))
            continue;
        const QString text = QString::fromUtf8(in.readAll());
        in.close();
        // rebuild the text by hand (a "\\1" back-reference would break on names starting with a digit)
        QString updated;
        int last = 0;
        auto matches = re.globalMatch(text);
        while (matches.hasNext()) {
            const auto m = matches.next();
            updated += text.mid(last, int(m.capturedStart()) - last);
            updated += QStringLiteral("[[") + m.captured(1) + newName + m.captured(2) + QStringLiteral("]]");
            last = int(m.capturedEnd());
        }
        updated += text.mid(last);
        if (updated == text)
            continue;
        QSaveFile out(path);
        if (out.open(QIODevice::WriteOnly)) {
            out.write(updated.toUtf8());
            if (out.commit())
                changed << path;
        }
    }
    return changed;
}
