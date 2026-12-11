#include "Navigator.h"

#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStyle>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

namespace {
constexpr int PathRole = Qt::UserRole;
constexpr int KindRole = Qt::UserRole + 1;
constexpr int NameRole = Qt::UserRole + 2;
}

Navigator::Navigator(QWidget *parent) : QWidget(parent)
{
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(4);

    auto *top = new QHBoxLayout;
    top->setContentsMargins(6, 2, 6, 0);
    m_up = new QToolButton;
    m_up->setText(QStringLiteral("↑"));
    m_up->setAutoRaise(true);
    m_up->setToolTip(tr("Parent folder (Ctrl+0)"));
    m_path = new QLabel;
    m_path->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    top->addWidget(m_up);
    top->addWidget(m_path, 1);
    lay->addLayout(top);

    auto *buttons = new QHBoxLayout;
    buttons->setContentsMargins(6, 0, 6, 0);
    m_newNote = new QPushButton(tr("+ Note"));
    m_newFolder = new QPushButton(tr("+ Folder"));
    m_newNote->setToolTip(tr("New note in the current folder (Ctrl+N)"));
    m_newFolder->setToolTip(tr("New folder in the current folder (Ctrl+Shift+N)"));
    buttons->addWidget(m_newNote);
    buttons->addWidget(m_newFolder);
    lay->addLayout(buttons);

    m_tree = new QTreeWidget;
    m_tree->setHeaderHidden(true);
    m_tree->setFrameShape(QFrame::NoFrame);
    m_tree->setIndentation(14);
    m_tree->setIconSize(QSize(16, 16));
    m_tree->setUniformRowHeights(true);
    m_tree->setExpandsOnDoubleClick(false);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->installEventFilter(this);
    lay->addWidget(m_tree, 1);

    connect(m_up, &QToolButton::clicked, this, &Navigator::goUp);
    connect(m_newNote, &QPushButton::clicked, this, &Navigator::newNoteRequested);
    connect(m_newFolder, &QPushButton::clicked, this, &Navigator::newFolderRequested);
    connect(m_tree, &QTreeWidget::itemClicked, this,
            [this](QTreeWidgetItem *it, int) { activateItem(it); });

    setVault(QString());
}

bool Navigator::atRoot() const
{
    return QDir::cleanPath(m_dir) == QDir::cleanPath(m_root);
}

void Navigator::setVault(const QString &root)
{
    m_root = root.isEmpty() ? QString() : QDir::cleanPath(root);
    m_dir = m_root;
    m_active.clear();
    m_tree->clear();
    refresh();
}

void Navigator::populate(QTreeWidgetItem *parent, const QString &dir, int depth)
{
    if (depth > 12)                      // guards against symlink loops
        return;
    QStyle *st = style();
    const QDir d(dir);

    auto make = [&](const QFileInfo &fi, const QString &name, Kind kind) {
        auto *it = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(m_tree);
        it->setIcon(0, st->standardIcon(kind == KindFolder ? QStyle::SP_DirIcon : QStyle::SP_FileIcon));
        it->setData(0, PathRole, QDir::cleanPath(fi.absoluteFilePath()));
        it->setData(0, KindRole, int(kind));
        it->setData(0, NameRole, name);
        it->setText(0, name);
        it->setSizeHint(0, QSize(0, 26));
        return it;
    };

    const auto folders = d.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo &fi : folders) {
        QTreeWidgetItem *it = make(fi, fi.fileName(), KindFolder);
        populate(it, fi.absoluteFilePath(), depth + 1);
    }
    const auto files = d.entryInfoList({QStringLiteral("*.md")}, QDir::Files, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo &fi : files)
        make(fi, fi.completeBaseName(), KindFile);
}

void Navigator::refresh()
{
    QSet<QString> expanded;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it) {
        if ((*it)->isExpanded())
            expanded.insert((*it)->data(0, PathRole).toString());
    }

    {
        QSignalBlocker block(m_tree);
        m_tree->clear();
        if (!m_root.isEmpty()) {
            populate(nullptr, m_root, 0);
            for (QTreeWidgetItemIterator it(m_tree); *it; ++it) {
                if (expanded.contains((*it)->data(0, PathRole).toString()))
                    (*it)->setExpanded(true);
            }
        }
    }

    const bool has = !m_root.isEmpty();
    m_newNote->setEnabled(has);
    m_newFolder->setEnabled(has);

    if (has && (!QDir(m_dir).exists() || !(atRoot() || m_dir.startsWith(m_root + QLatin1Char('/')))))
        m_dir = m_root;
    if (has && !atRoot())
        expandAncestors(itemForPath(m_dir));
    renumber();
    updateHeader();
    selectCurrent();
}

QTreeWidgetItem *Navigator::itemForPath(const QString &path) const
{
    const QString wanted = QDir::cleanPath(path);
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it) {
        if ((*it)->data(0, PathRole).toString() == wanted)
            return *it;
    }
    return nullptr;
}

void Navigator::expandAncestors(QTreeWidgetItem *item)
{
    for (QTreeWidgetItem *p = item ? item->parent() : nullptr; p; p = p->parent())
        p->setExpanded(true);
}

void Navigator::renumber()
{
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        (*it)->setText(0, (*it)->data(0, NameRole).toString());

    auto number = [](QTreeWidgetItem *item, int n) {
        item->setText(0, QStringLiteral("%1   %2").arg(n).arg(item->data(0, NameRole).toString()));
    };

    int n = 0;
    if (atRoot()) {                                   // root: number the top-level folders
        for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
            QTreeWidgetItem *it = m_tree->topLevelItem(i);
            if (it->data(0, KindRole).toInt() == KindFolder && ++n <= 9)
                number(it, n);
        }
    } else if (QTreeWidgetItem *cur = itemForPath(m_dir)) {   // inside a folder: number its notes
        for (int i = 0; i < cur->childCount(); ++i) {
            QTreeWidgetItem *it = cur->child(i);
            if (it->data(0, KindRole).toInt() == KindFile && ++n <= 9)
                number(it, n);
        }
    }
}

void Navigator::updateHeader()
{
    const bool has = !m_root.isEmpty();
    m_up->setEnabled(has && !atRoot());
    if (!has) {
        m_path->clear();
        m_path->setToolTip(QString());
        return;
    }
    const QString rel = atRoot() ? QString() : QDir(m_root).relativeFilePath(m_dir);
    m_path->setText(QStringLiteral("/") + rel);
    m_path->setToolTip(m_path->text());
}

void Navigator::selectCurrent()
{
    QSignalBlocker block(m_tree);
    m_tree->clearSelection();
    m_tree->setCurrentItem(nullptr);
    QTreeWidgetItem *target = nullptr;
    if (!m_active.isEmpty()) {
        QTreeWidgetItem *f = itemForPath(m_active);
        if (f && QDir::cleanPath(QFileInfo(m_active).absolutePath()) == m_dir)
            target = f;
    }
    if (!target && !atRoot())
        target = itemForPath(m_dir);
    if (target) {
        m_tree->setCurrentItem(target);
        m_tree->scrollToItem(target);
    }
}

void Navigator::setCurrentDir(const QString &dir)
{
    QString clean = QDir::cleanPath(dir);
    if (m_root.isEmpty() || !(clean == m_root || clean.startsWith(m_root + QLatin1Char('/'))))
        clean = m_root;
    m_dir = clean;
    if (!m_root.isEmpty() && !atRoot()) {
        if (QTreeWidgetItem *it = itemForPath(m_dir)) {
            expandAncestors(it);
            it->setExpanded(true);
        }
    }
    renumber();
    updateHeader();
    selectCurrent();
}

void Navigator::goUp()
{
    if (m_root.isEmpty() || atRoot())
        return;
    setCurrentDir(QFileInfo(m_dir).absolutePath());
}

void Navigator::setActivePath(const QString &path)
{
    if (path.isEmpty() || m_root.isEmpty()) {
        m_active.clear();
        selectCurrent();
        return;
    }
    m_active = QDir::cleanPath(path);
    // The open note's folder becomes the current folder (so Ctrl+1..9 apply to it).
    setCurrentDir(QFileInfo(m_active).absolutePath());
}

void Navigator::activateItem(QTreeWidgetItem *item)
{
    if (!item)
        return;
    const QString path = item->data(0, PathRole).toString();
    if (item->data(0, KindRole).toInt() == KindFolder) {
        setCurrentDir(path);                       // expands it; other folders stay visible
    } else {
        setCurrentDir(QFileInfo(path).absolutePath());
        emit fileActivated(path);
    }
}

void Navigator::activateNumber(int n)
{
    if (m_root.isEmpty() || n < 1)
        return;
    int k = 0;
    if (atRoot()) {
        for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
            QTreeWidgetItem *it = m_tree->topLevelItem(i);
            if (it->data(0, KindRole).toInt() == KindFolder && ++k == n) {
                activateItem(it);
                return;
            }
        }
    } else if (QTreeWidgetItem *cur = itemForPath(m_dir)) {
        for (int i = 0; i < cur->childCount(); ++i) {
            QTreeWidgetItem *it = cur->child(i);
            if (it->data(0, KindRole).toInt() == KindFile && ++k == n) {
                activateItem(it);
                return;
            }
        }
    }
}

bool Navigator::eventFilter(QObject *obj, QEvent *ev)
{
    if (obj == m_tree && ev->type() == QEvent::KeyPress) {
        auto *k = static_cast<QKeyEvent *>(ev);
        if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
            activateItem(m_tree->currentItem());
            return true;
        }
        if (k->key() == Qt::Key_Backspace) {
            goUp();
            return true;
        }
    }
    return QWidget::eventFilter(obj, ev);
}
