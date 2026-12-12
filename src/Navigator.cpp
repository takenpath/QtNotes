#include "Navigator.h"

#include "Icons.h"

#include <QApplication>
#include <QMenu>
#include <QSettings>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

namespace {
constexpr int PathRole = Qt::UserRole;
constexpr int KindRole = Qt::UserRole + 1;
constexpr int NumberRole = Qt::UserRole + 2;
constexpr int PinnedRole = Qt::UserRole + 3;
constexpr int FolderKind = 1;
constexpr int FileKind = 2;
}

// Draws folders in bold, notes slightly dimmer, and the optional Ctrl+N badge on the right.
// The badge is painted, not part of the text, so rows never shift when numbers change.
class TreeDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    bool showNumbers = false;
    QIcon pinIcon;

    void initStyleOption(QStyleOptionViewItem *o, const QModelIndex &i) const override
    {
        QStyledItemDelegate::initStyleOption(o, i);
        if (i.data(KindRole).toInt() == FolderKind) {
            o->font.setBold(true);
        } else if (!(o->state & QStyle::State_Selected)) {
            const QColor t = o->palette.color(QPalette::Text);
            const QColor b = o->palette.color(QPalette::Base);
            o->palette.setColor(QPalette::Text,
                                QColor::fromRgbF(t.redF() * 0.78 + b.redF() * 0.22,
                                                 t.greenF() * 0.78 + b.greenF() * 0.22,
                                                 t.blueF() * 0.78 + b.blueF() * 0.22));
        }
    }

    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override
    {
        QStyledItemDelegate::paint(p, opt, idx);
        int right = opt.rect.right() - 8;                       // next free x on the right edge
        if (idx.data(PinnedRole).toBool()) {
            const QRect r(right - 14, opt.rect.center().y() - 7, 14, 14);
            pinIcon.paint(p, r);
            right -= 20;
        }
        const int n = idx.data(NumberRole).toInt();
        if (!showNumbers || n <= 0)
            return;
        p->save();
        QFont f = opt.font;
        f.setBold(false);
        f.setPointSize(qMax(7, f.pointSize() - 1));
        p->setFont(f);
        const QFontMetrics fm(f);
        const QString t = QString::number(n);
        const int w = qMax(fm.horizontalAdvance(t) + 10, 18);
        const int h = fm.height() + 2;
        const QRect r(right - w, opt.rect.center().y() - h / 2, w, h);
        QColor c = opt.palette.color((opt.state & QStyle::State_Selected) ? QPalette::HighlightedText
                                                                           : QPalette::Text);
        c.setAlphaF(0.65);
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(c);
        p->drawRoundedRect(r, 4, 4);
        p->drawText(r, Qt::AlignCenter, t);
        p->restore();
    }
};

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
    m_delegate = new TreeDelegate(m_tree);
    m_tree->setItemDelegate(m_delegate);
    m_tree->setHeaderHidden(true);
    m_tree->setFrameShape(QFrame::NoFrame);
    m_tree->setIndentation(18);
    m_tree->setIconSize(QSize(18, 18));
    m_tree->setUniformRowHeights(true);
    m_tree->setExpandsOnDoubleClick(false);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->installEventFilter(this);
    lay->addWidget(m_tree, 1);
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this, &Navigator::showContextMenu);

    connect(m_up, &QToolButton::clicked, this, &Navigator::goUp);
    connect(m_newNote, &QPushButton::clicked, this, &Navigator::newNoteRequested);
    connect(m_newFolder, &QPushButton::clicked, this, &Navigator::newFolderRequested);
    connect(m_tree, &QTreeWidget::itemClicked, this,
            [this](QTreeWidgetItem *it, int) { onItemClicked(it); });

    setDark(true);
    setVault(QString());
}

bool Navigator::atRoot() const
{
    return QDir::cleanPath(m_dir) == QDir::cleanPath(m_root);
}

void Navigator::setShowNumbers(bool on)
{
    m_delegate->showNumbers = on;
    m_tree->viewport()->update();
}

void Navigator::setVault(const QString &root)
{
    m_root = root.isEmpty() ? QString() : QDir::cleanPath(root);
    loadPins();
    m_dir = m_root;
    m_active.clear();
    m_tree->clear();
    refresh();
}

QIcon Navigator::iconFor(int kind) const
{
    return kind == FolderKind ? m_folderIcon : m_fileIcon;
}

void Navigator::setDark(bool dark)
{
    m_dark = dark;
    m_folderIcon = Icons::folder(QColor(dark ? "#f0b84a" : "#d99a1c"));   // warm, bright folders
    m_fileIcon = Icons::file(QColor(dark ? "#b4bccb" : "#5b6475"));
    m_delegate->pinIcon = Icons::pin(QColor(dark ? "#f0b84a" : "#d99a1c"));
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it)
        (*it)->setIcon(0, iconFor((*it)->data(0, KindRole).toInt()));
    m_tree->viewport()->update();
}

void Navigator::populate(QTreeWidgetItem *parent, const QString &dir, int depth)
{
    if (depth > 12)                      // guards against symlink loops
        return;
    const QDir d(dir);

    auto make = [&](const QFileInfo &fi, const QString &name, int kind) {
        auto *it = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(m_tree);
        const QString path = QDir::cleanPath(fi.absoluteFilePath());
        it->setIcon(0, iconFor(kind));
        it->setData(0, PathRole, path);
        it->setData(0, KindRole, kind);
        it->setData(0, PinnedRole, m_pinned.contains(path));
        it->setText(0, name);
        it->setSizeHint(0, QSize(0, 28));
        return it;
    };

    const auto folders = d.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    const auto files = d.entryInfoList({QStringLiteral("*.md")}, QDir::Files, QDir::Name | QDir::IgnoreCase);
    // order: pinned folders, pinned notes, then the rest (folders first)
    for (bool pinned : {true, false}) {
        for (const QFileInfo &fi : folders) {
            if (m_pinned.contains(QDir::cleanPath(fi.absoluteFilePath())) != pinned)
                continue;
            QTreeWidgetItem *it = make(fi, fi.fileName(), FolderKind);
            populate(it, fi.absoluteFilePath(), depth + 1);
        }
        for (const QFileInfo &fi : files) {
            if (m_pinned.contains(QDir::cleanPath(fi.absoluteFilePath())) != pinned)
                continue;
            make(fi, fi.completeBaseName(), FileKind);
        }
    }
}

// ---------- pins ----------

static QString pinKey(const QString &root)
{
    return QStringLiteral("pins/") + QString::fromLatin1(root.toUtf8().toBase64(QByteArray::Base64UrlEncoding));
}

void Navigator::loadPins()
{
    m_pinned.clear();
    if (m_root.isEmpty())
        return;
    const QStringList rel = QSettings().value(pinKey(m_root)).toStringList();
    for (const QString &r : rel)
        m_pinned.insert(QDir::cleanPath(QDir(m_root).filePath(r)));
}

void Navigator::savePins() const
{
    if (m_root.isEmpty())
        return;
    QStringList rel;
    for (const QString &p : m_pinned)
        rel << QDir(m_root).relativeFilePath(p);
    rel.sort();
    QSettings().setValue(pinKey(m_root), rel);
}

bool Navigator::isPinned(const QString &path) const
{
    return m_pinned.contains(QDir::cleanPath(path));
}

void Navigator::setPinned(const QString &path, bool pinned)
{
    const QString clean = QDir::cleanPath(path);
    if (pinned)
        m_pinned.insert(clean);
    else
        m_pinned.remove(clean);
    savePins();
    refresh();
}

void Navigator::pathChanged(const QString &oldPath, const QString &newPath)
{
    const QString o = QDir::cleanPath(oldPath), n = QDir::cleanPath(newPath);
    QSet<QString> updated;
    for (const QString &p : std::as_const(m_pinned)) {
        if (p == o || p.startsWith(o + QLatin1Char('/')))
            updated.insert(n + p.mid(o.size()));
        else
            updated.insert(p);
    }
    m_pinned = updated;
    savePins();
    if (m_active == o || m_active.startsWith(o + QLatin1Char('/')))
        m_active = n + m_active.mid(o.size());
    if (m_dir == o || m_dir.startsWith(o + QLatin1Char('/')))
        m_dir = n + m_dir.mid(o.size());
}

void Navigator::pathRemoved(const QString &path)
{
    const QString o = QDir::cleanPath(path);
    for (auto it = m_pinned.begin(); it != m_pinned.end();) {
        if (*it == o || it->startsWith(o + QLatin1Char('/')))
            it = m_pinned.erase(it);
        else
            ++it;
    }
    savePins();
    if (m_active == o || m_active.startsWith(o + QLatin1Char('/')))
        m_active.clear();
}

// ---------- right-click menu ----------

void Navigator::showContextMenu(const QPoint &pos)
{
    if (m_root.isEmpty())
        return;
    QMenu menu(this);
    QTreeWidgetItem *item = m_tree->itemAt(pos);
    if (!item) {                                       // empty area
        menu.addAction(tr("New note"), this, [this] { emit newNoteRequested(); });
        menu.addAction(tr("New folder"), this, [this] { emit newFolderRequested(); });
        menu.exec(m_tree->viewport()->mapToGlobal(pos));
        return;
    }

    const QString path = item->data(0, PathRole).toString();
    const bool folder = item->data(0, KindRole).toInt() == FolderKind;
    const bool pinned = isPinned(path);

    if (folder) {
        menu.addAction(tr("New note here"), this, [this, path] { setCurrentDir(path); emit newNoteRequested(); });
        menu.addAction(tr("New folder here"), this, [this, path] { setCurrentDir(path); emit newFolderRequested(); });
    } else {
        menu.addAction(tr("Open in new tab"), this, [this, path] { emit openInNewTabRequested(path); });
    }
    menu.addSeparator();
    menu.addAction(tr("Rename…"), this, [this, path] { emit renameRequested(path); });
    menu.addAction(tr("Make a copy"), this, [this, path] { emit duplicateRequested(path); });
    menu.addAction(pinned ? tr("Unpin") : tr("Pin to top"), this, [this, path, pinned] { setPinned(path, !pinned); });
    menu.addSeparator();
    menu.addAction(tr("Delete"), this, [this, path] { emit deleteRequested(path); });
    menu.exec(m_tree->viewport()->mapToGlobal(pos));
}

void Navigator::refresh()
{
    const int scroll = m_tree->verticalScrollBar()->value();   // keep the tree where it is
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
    renumber();
    updateHeader();
    selectCurrent(false);
    m_tree->doItemsLayout();
    m_tree->verticalScrollBar()->setValue(scroll);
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
        (*it)->setData(0, NumberRole, 0);

    int n = 0;
    if (atRoot()) {                                   // root: number the top-level folders
        for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
            QTreeWidgetItem *it = m_tree->topLevelItem(i);
            if (it->data(0, KindRole).toInt() == FolderKind && ++n <= 9)
                it->setData(0, NumberRole, n);
        }
    } else if (QTreeWidgetItem *cur = itemForPath(m_dir)) {   // inside a folder: number its notes
        for (int i = 0; i < cur->childCount(); ++i) {
            QTreeWidgetItem *it = cur->child(i);
            if (it->data(0, KindRole).toInt() == FileKind && ++n <= 9)
                it->setData(0, NumberRole, n);
        }
    }
    m_tree->viewport()->update();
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

void Navigator::selectCurrent(bool scroll)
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
        if (scroll)
            m_tree->scrollToItem(target);        // only scrolls if the row isn't already visible
    }
}

void Navigator::setCurrentDirInternal(const QString &dir, bool expand, bool scroll)
{
    QString clean = QDir::cleanPath(dir);
    if (m_root.isEmpty() || !(clean == m_root || clean.startsWith(m_root + QLatin1Char('/'))))
        clean = m_root;
    m_dir = clean;
    if (expand && !m_root.isEmpty() && !atRoot()) {
        if (QTreeWidgetItem *it = itemForPath(m_dir)) {
            expandAncestors(it);
            it->setExpanded(true);
        }
    }
    renumber();
    updateHeader();
    selectCurrent(scroll);
}

void Navigator::setCurrentDir(const QString &dir)
{
    setCurrentDirInternal(dir, true, true);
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
        selectCurrent(false);
        return;
    }
    m_active = QDir::cleanPath(path);
    // The open note's folder becomes the current folder (so Ctrl+1..9 apply to it).
    setCurrentDir(QFileInfo(m_active).absolutePath());
}

// A mouse click: folders toggle open/closed and become the current folder;
// notes open. Nothing scrolls, so the tree stays exactly where it is.
void Navigator::onItemClicked(QTreeWidgetItem *item)
{
    if (!item)
        return;
    const QString path = item->data(0, PathRole).toString();
    if (item->data(0, KindRole).toInt() == FolderKind) {
        // the second click of a double-click must not undo the first one
        const bool quickRepeat = m_lastClickPath == path && m_clickTimer.isValid()
                                 && m_clickTimer.elapsed() < QApplication::doubleClickInterval();
        m_lastClickPath = path;
        m_clickTimer.restart();
        if (!quickRepeat)
            item->setExpanded(!item->isExpanded());
        setCurrentDirInternal(path, false, false);
    } else {
        m_active = path;
        setCurrentDirInternal(QFileInfo(path).absolutePath(), false, false);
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
            if (it->data(0, KindRole).toInt() == FolderKind && ++k == n) {
                setCurrentDir(it->data(0, PathRole).toString());    // enter + expand
                return;
            }
        }
    } else if (QTreeWidgetItem *cur = itemForPath(m_dir)) {
        for (int i = 0; i < cur->childCount(); ++i) {
            QTreeWidgetItem *it = cur->child(i);
            if (it->data(0, KindRole).toInt() == FileKind && ++k == n) {
                m_active = it->data(0, PathRole).toString();
                emit fileActivated(m_active);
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
            onItemClicked(m_tree->currentItem());
            return true;
        }
        if (k->key() == Qt::Key_Backspace) {
            goUp();
            return true;
        }
    }
    return QWidget::eventFilter(obj, ev);
}
