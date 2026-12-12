#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>

// A "vault" is a folder of markdown notes. The Vault keeps an in-memory index
// of note names and [[wiki links]] so we can resolve links and compute backlinks.
class Vault : public QObject
{
    Q_OBJECT
public:
    explicit Vault(QObject *parent = nullptr);

    void setRoot(const QString &dir);
    QString root() const { return m_root; }

    void rescan();
    void updateFile(const QString &path);

    QStringList allNotes() const;                       // absolute paths, sorted
    QString resolve(const QString &linkName) const;     // link text -> path ("" if missing)
    QStringList backlinksFor(const QString &path) const;
    QString createNote(const QString &name, const QString &dir = QString());
    QString relativePath(const QString &path) const;
    QString createFolder(const QString &name, const QString &dir = QString());

    // After renaming a note: rewrite [[oldName]] links in other notes. Returns the files changed.
    QStringList rewriteLinks(const QString &oldName, const QString &newName,
                             const QStringList &skipPaths, const QString &excludePath);

    static QString sanitizeName(const QString &name);

    static QString titleOf(const QString &path);
    static QStringList extractLinks(const QString &text);

signals:
    void indexChanged();

private:
    void index(const QString &path);

    QString m_root;
    QHash<QString, QString> m_byName;      // lowercase note name -> path
    QHash<QString, QStringList> m_links;   // path -> lowercase link targets
};
