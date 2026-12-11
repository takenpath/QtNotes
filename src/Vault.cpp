#include "Vault.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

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
