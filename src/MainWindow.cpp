#include "MainWindow.h"

#include "Navigator.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDate>
#include <QDialog>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

// Lets Up/Down in the search box move the selection in the result list.
class ListKeyForwarder : public QObject
{
public:
    ListKeyForwarder(QListWidget *list, QObject *parent) : QObject(parent), m_list(list) {}

protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::KeyPress) {
            auto *k = static_cast<QKeyEvent *>(e);
            if (k->key() == Qt::Key_Down || k->key() == Qt::Key_Up) {
                QCoreApplication::sendEvent(m_list, k);
                return true;
            }
        }
        return false;
    }

private:
    QListWidget *m_list;
};

bool isSubsequence(const QString &hay, const QString &needle)
{
    int j = 0;
    for (const QChar &c : hay) {
        if (j < needle.size() && c.toLower() == needle.at(j).toLower())
            ++j;
    }
    return j == needle.size();
}

QPalette makePalette(bool dark)
{
    QPalette p;
    auto set = [&p](QPalette::ColorRole r, const char *c) { p.setColor(r, QColor(c)); };
    if (dark) {
        set(QPalette::Window, "#2b2d33");        set(QPalette::WindowText, "#d7dae0");
        set(QPalette::Base, "#1e2025");          set(QPalette::AlternateBase, "#25272d");
        set(QPalette::Text, "#d7dae0");          set(QPalette::Button, "#33363d");
        set(QPalette::ButtonText, "#d7dae0");    set(QPalette::ToolTipBase, "#33363d");
        set(QPalette::ToolTipText, "#d7dae0");   set(QPalette::PlaceholderText, "#6b7089");
        set(QPalette::BrightText, "#ff5555");    set(QPalette::Highlight, "#3d59a1");
        set(QPalette::HighlightedText, "#ffffff");
        set(QPalette::Link, "#7aa2f7");          set(QPalette::LinkVisited, "#bb9af7");
        for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
            p.setColor(QPalette::Disabled, role, QColor("#6b7089"));
    } else {
        set(QPalette::Window, "#eceef2");        set(QPalette::WindowText, "#1f2328");
        set(QPalette::Base, "#ffffff");          set(QPalette::AlternateBase, "#f6f8fa");
        set(QPalette::Text, "#1f2328");          set(QPalette::Button, "#e2e5ea");
        set(QPalette::ButtonText, "#1f2328");    set(QPalette::ToolTipBase, "#ffffdc");
        set(QPalette::ToolTipText, "#1f2328");   set(QPalette::PlaceholderText, "#8b93a1");
        set(QPalette::BrightText, "#c00000");    set(QPalette::Highlight, "#cfe0ff");
        set(QPalette::HighlightedText, "#0b1f4d");
        set(QPalette::Link, "#0b57d0");          set(QPalette::LinkVisited, "#7a3cb8");
        for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
            p.setColor(QPalette::Disabled, role, QColor("#9aa1ad"));
    }
    return p;
}

} // namespace

MainWindow::MainWindow(const QString &vaultDir)
{
    resize(1200, 760);
    setWindowTitle(QStringLiteral("QtNotes"));

    QSettings s;
    m_dark = s.value(QStringLiteral("dark"), true).toBool();   // dark by default
    m_autosave = s.value(QStringLiteral("autosave"), false).toBool();

    buildUi();
    buildMenus();
    setTheme(m_dark);

    restoreGeometry(s.value(QStringLiteral("geometry")).toByteArray());
    restoreState(s.value(QStringLiteral("state")).toByteArray());

    // The app always opens first. A vault is reopened only if one was used before
    // (or passed on the command line); otherwise you pick one from the sidebar.
    QString dir = vaultDir.isEmpty() ? s.value(QStringLiteral("vault")).toString() : vaultDir;
    if (!dir.isEmpty() && QDir(dir).exists())
        openVault(dir);
    else
        updateCentral();
}

void MainWindow::buildUi()
{
    // Center: tabs of notes, or an empty-state page
    m_tabs = new QTabWidget;
    m_tabs->setTabsClosable(true);
    m_tabs->setMovable(true);
    m_tabs->setDocumentMode(true);
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, &MainWindow::closeTab);
    connect(m_tabs, &QTabWidget::currentChanged, this, [this] {
        NoteView *v = currentView();
        m_nav->setActivePath(v ? v->path() : QString());
        refreshBacklinks();
        updateStatus();
    });

    m_empty = new QWidget;
    auto *el = new QVBoxLayout(m_empty);
    m_emptyTitle = new QLabel;
    QFont tf = m_emptyTitle->font();
    tf.setPointSize(tf.pointSize() + 8);
    m_emptyTitle->setFont(tf);
    m_emptyTitle->setAlignment(Qt::AlignCenter);
    m_emptyHint = new QLabel;
    m_emptyHint->setAlignment(Qt::AlignCenter);
    m_emptyHint->setWordWrap(true);
    m_emptyOpen = new QPushButton(tr("Open folder as vault…"));
    m_emptyCreate = new QPushButton(tr("Create new vault…"));
    connect(m_emptyOpen, &QPushButton::clicked, this, &MainWindow::chooseVault);
    connect(m_emptyCreate, &QPushButton::clicked, this, &MainWindow::createVault);
    auto *btnRow = new QHBoxLayout;
    btnRow->addStretch();
    btnRow->addWidget(m_emptyOpen);
    btnRow->addWidget(m_emptyCreate);
    btnRow->addStretch();
    el->addStretch();
    el->addWidget(m_emptyTitle);
    el->addWidget(m_emptyHint);
    el->addLayout(btnRow);
    el->addStretch();

    m_stack = new QStackedWidget;
    m_stack->addWidget(m_empty);
    m_stack->addWidget(m_tabs);
    setCentralWidget(m_stack);

    // Left: current-vault button + folder navigator
    auto *side = new QWidget;
    auto *sl = new QVBoxLayout(side);
    sl->setContentsMargins(0, 0, 0, 0);
    sl->setSpacing(0);

    m_vaultBtn = new QToolButton;
    m_vaultBtn->setAutoRaise(true);
    m_vaultBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_vaultBtn->setMinimumHeight(38);
    {   // name on the left, arrow on the right (no stylesheet, so the theme palette applies)
        auto *bl = new QHBoxLayout(m_vaultBtn);
        bl->setContentsMargins(10, 0, 10, 0);
        m_vaultName = new QLabel;
        QFont bf = m_vaultName->font();
        bf.setBold(true);
        m_vaultName->setFont(bf);
        auto *arrow = new QLabel(QStringLiteral("▾"));
        for (QLabel *l : {m_vaultName, arrow})
            l->setAttribute(Qt::WA_TransparentForMouseEvents);
        bl->addWidget(m_vaultName, 1);
        bl->addWidget(arrow);
    }
    connect(m_vaultBtn, &QToolButton::clicked, this, &MainWindow::showVaultMenu);

    m_nav = new Navigator;
    connect(m_nav, &Navigator::fileActivated, this, &MainWindow::openNote);
    connect(m_nav, &Navigator::newNoteRequested, this, &MainWindow::newNote);
    connect(m_nav, &Navigator::newFolderRequested, this, &MainWindow::newFolder);

    sl->addWidget(m_vaultBtn);
    sl->addWidget(m_nav, 1);

    auto *files = new QDockWidget(tr("Files"), this);
    files->setObjectName(QStringLiteral("filesDock"));
    files->setTitleBarWidget(new QWidget);          // no title bar; toggle with Ctrl+B
    files->setWidget(side);
    files->setMinimumWidth(190);
    addDockWidget(Qt::LeftDockWidgetArea, files);

    // Right: backlinks
    m_backlinks = new QListWidget;
    connect(m_backlinks, &QListWidget::itemActivated, this, [this](QListWidgetItem *it) {
        openNote(it->data(Qt::UserRole).toString());
    });
    auto *back = new QDockWidget(tr("Backlinks"), this);
    back->setObjectName(QStringLiteral("backlinksDock"));
    back->setWidget(m_backlinks);
    addDockWidget(Qt::RightDockWidgetArea, back);

    m_words = new QLabel;
    statusBar()->addPermanentWidget(m_words);

    connect(&m_vault, &Vault::indexChanged, this, &MainWindow::refreshBacklinks);
}

void MainWindow::buildMenus()
{
    QMenu *file = menuBar()->addMenu(tr("&File"));
    file->addAction(tr("&New Note"), QKeySequence::New, this, &MainWindow::newNote);
    file->addAction(tr("New &Folder"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N), this, &MainWindow::newFolder);
    file->addAction(tr("&Daily Note"), QKeySequence(Qt::CTRL | Qt::Key_D), this, &MainWindow::openDailyNote);
    file->addAction(tr("&Quick Switcher…"), QKeySequence(Qt::CTRL | Qt::Key_O), this, &MainWindow::quickSwitcher);
    file->addSeparator();
    file->addAction(tr("&Vaults…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O), this, &MainWindow::showVaultMenu);
    file->addAction(tr("&Save"), QKeySequence::Save, this, [this] {
        if (auto *v = currentView())
            v->save();
    });
    QAction *autosave = file->addAction(tr("&Autosave"));
    autosave->setCheckable(true);
    autosave->setChecked(m_autosave);
    connect(autosave, &QAction::toggled, this, [this](bool on) {
        m_autosave = on;
        QSettings().setValue(QStringLiteral("autosave"), on);
        for (int i = 0; i < m_tabs->count(); ++i) {
            if (auto *v = qobject_cast<NoteView *>(m_tabs->widget(i)))
                v->setAutosave(on);
        }
    });
    file->addAction(tr("&Close Tab"), QKeySequence::Close, this, [this] {
        if (m_tabs->count())
            closeTab(m_tabs->currentIndex());
    });
    file->addSeparator();
    file->addAction(tr("&Quit"), QKeySequence::Quit, this, &QWidget::close);

    QMenu *nav = menuBar()->addMenu(tr("&Navigate"));
    auto *next = nav->addAction(tr("Next Tab"), this, [this] { cycleTab(+1); });
    next->setShortcuts(QKeySequence::NextChild);                  // Ctrl+Tab
    auto *prev = nav->addAction(tr("Previous Tab"), this, [this] { cycleTab(-1); });
    prev->setShortcuts(QKeySequence::PreviousChild);              // Ctrl+Shift+Tab
    nav->addSeparator();
    auto *up = nav->addAction(tr("Up One Folder"), this, [this] { m_nav->goUp(); });
    up->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
    // Ctrl+1..9: at the vault root -> Nth folder; inside a folder -> Nth note
    for (int i = 1; i <= 9; ++i) {
        auto *a = new QAction(tr("Select item %1").arg(i), this);
        a->setShortcut(QKeySequence(Qt::CTRL | static_cast<Qt::Key>(Qt::Key_0 + i)));
        connect(a, &QAction::triggered, this, [this, i] { m_nav->activateNumber(i); });
        addAction(a);
    }

    QMenu *view = menuBar()->addMenu(tr("&View"));
    view->addAction(tr("Cycle Editor / Split / Preview"), QKeySequence(Qt::CTRL | Qt::Key_E), this, &MainWindow::cycleMode);
    view->addSeparator();
    for (auto *dock : findChildren<QDockWidget *>()) {
        QAction *t = dock->toggleViewAction();
        if (dock->objectName() == QLatin1String("filesDock"))
            t->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_B));
        view->addAction(t);
    }
    view->addSeparator();
    QMenu *theme = view->addMenu(tr("Theme"));
    auto *group = new QActionGroup(this);
    QAction *dark = theme->addAction(tr("Dark"));
    QAction *light = theme->addAction(tr("Light"));
    for (QAction *a : {dark, light}) {
        a->setCheckable(true);
        group->addAction(a);
    }
    dark->setChecked(m_dark);
    light->setChecked(!m_dark);
    connect(dark, &QAction::triggered, this, [this] { setTheme(true); });
    connect(light, &QAction::triggered, this, [this] { setTheme(false); });
}

// ---------- vaults ----------

QStringList MainWindow::knownVaults() const
{
    QStringList out;
    for (const QString &d : QSettings().value(QStringLiteral("vaults")).toStringList()) {
        if (QDir(d).exists())
            out << d;
    }
    return out;
}

void MainWindow::rememberVault(const QString &dir)
{
    QSettings s;
    QStringList l = s.value(QStringLiteral("vaults")).toStringList();
    l.removeAll(dir);
    l.prepend(dir);
    while (l.size() > 20)
        l.removeLast();
    s.setValue(QStringLiteral("vaults"), l);
}

void MainWindow::showVaultMenu()
{
    QMenu menu(this);
    const QStringList vaults = knownVaults();
    for (const QString &dir : vaults) {
        QAction *a = menu.addAction(QFileInfo(dir).fileName());
        a->setCheckable(true);
        a->setChecked(QDir::cleanPath(dir) == m_vault.root());
        connect(a, &QAction::triggered, this, [this, dir] { openVault(dir); });
    }
    if (vaults.isEmpty())
        menu.addAction(tr("(no vaults yet)"))->setEnabled(false);
    menu.addSeparator();
    menu.addAction(tr("Open folder as vault…"), this, &MainWindow::chooseVault);
    menu.addAction(tr("Create new vault…"), this, &MainWindow::createVault);
    menu.exec(m_vaultBtn->mapToGlobal(QPoint(0, m_vaultBtn->height())));
}

void MainWindow::chooseVault()
{
    const QString start = m_vault.root().isEmpty() ? QDir::homePath() : m_vault.root();
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Choose a folder to use as vault"), start);
    if (!dir.isEmpty())
        openVault(dir);
}

void MainWindow::createVault()
{
    const QString parent = QFileDialog::getExistingDirectory(
        this, tr("Where should the new vault folder be created?"), QDir::homePath());
    if (parent.isEmpty())
        return;
    bool ok = false;
    const QString name = Vault::sanitizeName(QInputDialog::getText(
        this, tr("New vault"), tr("Vault name:"), QLineEdit::Normal, QStringLiteral("Notes"), &ok));
    if (!ok || name.isEmpty())
        return;
    const QString path = QDir(parent).filePath(name);
    if (QDir().mkpath(path))
        openVault(path);
}

void MainWindow::openVault(const QString &dir)
{
    if (!maybeSaveAll())
        return;
    while (m_tabs->count())
        removeTabAt(0);

    m_vault.setRoot(dir);
    const QString root = m_vault.root();
    m_nav->setVault(root);
    rememberVault(root);
    QSettings().setValue(QStringLiteral("vault"), root);

    setVaultButton(QFileInfo(root).fileName(), tr("Switch vault (Ctrl+Shift+O)"));
    setWindowTitle(QStringLiteral("QtNotes — %1").arg(QFileInfo(root).fileName()));

    if (m_vault.allNotes().isEmpty())
        createWelcomeNote();

    const QString welcome = m_vault.resolve(QStringLiteral("Welcome"));
    const QString first = welcome.isEmpty() ? m_vault.allNotes().value(0) : welcome;
    if (!first.isEmpty())
        openNote(first);
    m_nav->refresh();
    updateCentral();
}

void MainWindow::createWelcomeNote()
{
    const QString path = m_vault.createNote(QStringLiteral("Welcome"));
    if (path.isEmpty())
        return;
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(R"MD(# Welcome to QtNotes

A small, local-first markdown notebook inspired by Obsidian.
Everything stays on your computer. No account, no internet.

## Getting around

- The button at the top of the sidebar shows the current vault. Click it to switch vaults.
- **Ctrl+1…9**: at the vault root this opens the Nth *folder*; inside a folder it opens the Nth *note*.
- **Ctrl+0** (or Backspace in the list) goes to the parent folder.
- **Ctrl+Tab** / **Ctrl+Shift+Tab** switch between open notes.
- **Ctrl+N** new note, **Ctrl+Shift+N** new folder, **Ctrl+O** quick switcher, **Ctrl+D** daily note.
- **Ctrl+E** cycles split / editor / preview, **Ctrl+B** hides the sidebar.
- **Ctrl+S** saves. QtNotes asks before you close a note with unsaved changes (turn on *Autosave* in the File menu if you prefer).

## Links

Link notes with wiki links like [[Ideas]]. Click the link in the preview
(or Ctrl+click it in the editor) to open it, or create it if it doesn't exist.
Notes that link here show up under *Backlinks*.

## Markdown

**bold**, *italic*, ~~strikethrough~~, `inline code`

- [ ] a task
- [x] a finished task

> A quote

| Feature | Status |
|---------|--------|
| Wiki links | yes |
| Backlinks | yes |

```cpp
int main() { return 0; }
```

#welcome #demo
)MD");
    }
    m_vault.updateFile(path);
}

// ---------- notes & tabs ----------

NoteView *MainWindow::currentView() const
{
    return qobject_cast<NoteView *>(m_tabs->currentWidget());
}

NoteView *MainWindow::viewForPath(const QString &path) const
{
    const QString wanted = QDir::cleanPath(path);
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto *v = qobject_cast<NoteView *>(m_tabs->widget(i));
        if (v && QDir::cleanPath(v->path()) == wanted)
            return v;
    }
    return nullptr;
}

void MainWindow::openNote(const QString &path)
{
    if (path.isEmpty())
        return;
    if (NoteView *existing = viewForPath(path)) {
        m_tabs->setCurrentWidget(existing);
        return;
    }

    auto *view = new NoteView(path, m_dark);
    view->setMode(m_mode);
    view->setAutosave(m_autosave);
    connect(view, &NoteView::linkActivated, this, &MainWindow::openLink);
    connect(view, &NoteView::modifiedChanged, this, [this, view] { updateTabTitle(view); });
    connect(view, &NoteView::saved, this, [this](const QString &p) { m_vault.updateFile(p); });
    connect(view, &NoteView::textEdited, this, &MainWindow::updateStatus);

    const int idx = m_tabs->addTab(view, Vault::titleOf(path));
    m_tabs->setTabToolTip(idx, m_vault.relativePath(path));
    m_tabs->setCurrentIndex(idx);
    updateCentral();
    view->focusEditor();
}

void MainWindow::openLink(const QString &name)
{
    QString path = m_vault.resolve(name);
    if (path.isEmpty())
        path = m_vault.createNote(name, m_nav->currentDir());
    m_nav->refresh();
    openNote(path);
}

void MainWindow::newNote()
{
    if (m_vault.root().isEmpty())
        return;
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("New note"), tr("Note name:"),
                                               QLineEdit::Normal, QString(), &ok);
    if (!ok || name.trimmed().isEmpty())
        return;
    const QString path = m_vault.createNote(name, m_nav->currentDir());
    m_nav->refresh();
    openNote(path);
}

void MainWindow::newFolder()
{
    if (m_vault.root().isEmpty())
        return;
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("New folder"), tr("Folder name:"),
                                               QLineEdit::Normal, QString(), &ok);
    if (!ok || name.trimmed().isEmpty())
        return;
    const QString path = m_vault.createFolder(name, m_nav->currentDir());
    if (path.isEmpty())
        return;
    m_nav->refresh();
    m_nav->setCurrentDir(path);         // select and expand the new folder
}

void MainWindow::openDailyNote()
{
    if (m_vault.root().isEmpty())
        return;
    const QString path = m_vault.createNote(QDate::currentDate().toString(Qt::ISODate));
    m_nav->refresh();
    openNote(path);
}

void MainWindow::quickSwitcher()
{
    if (m_vault.root().isEmpty())
        return;
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Quick switcher"));
    dlg.resize(480, 360);
    auto *lay = new QVBoxLayout(&dlg);
    auto *edit = new QLineEdit;
    edit->setPlaceholderText(tr("Find or create a note…"));
    auto *list = new QListWidget;
    lay->addWidget(edit);
    lay->addWidget(list);
    edit->installEventFilter(new ListKeyForwarder(list, &dlg));

    const QStringList notes = m_vault.allNotes();
    auto fill = [&](const QString &query) {
        list->clear();
        const QString q = query.trimmed();
        for (int pass = 0; pass < 2; ++pass) {          // substring matches first, then fuzzy
            for (const QString &path : notes) {
                const QString rel = m_vault.relativePath(path);
                const bool sub = q.isEmpty() || rel.contains(q, Qt::CaseInsensitive);
                const bool fuzzy = !sub && isSubsequence(rel, q);
                if ((pass == 0 && sub) || (pass == 1 && fuzzy)) {
                    auto *item = new QListWidgetItem(rel);
                    item->setData(Qt::UserRole, path);
                    list->addItem(item);
                }
            }
        }
        if (list->count())
            list->setCurrentRow(0);
    };
    connect(edit, &QLineEdit::textChanged, &dlg, fill);
    connect(edit, &QLineEdit::returnPressed, &dlg, &QDialog::accept);
    connect(list, &QListWidget::itemActivated, &dlg, &QDialog::accept);
    fill(QString());
    edit->setFocus();

    if (dlg.exec() != QDialog::Accepted)
        return;
    if (auto *item = list->currentItem())
        openNote(item->data(Qt::UserRole).toString());
    else if (!edit->text().trimmed().isEmpty())
        openLink(edit->text());          // nothing matched: create the note
}

void MainWindow::closeTab(int index)
{
    auto *v = qobject_cast<NoteView *>(m_tabs->widget(index));
    if (!v || !maybeSave(v))
        return;
    removeTabAt(index);
}

void MainWindow::removeTabAt(int index)
{
    QWidget *w = m_tabs->widget(index);
    m_tabs->removeTab(index);
    if (w)
        w->deleteLater();
    updateCentral();
}

bool MainWindow::maybeSave(NoteView *v)
{
    if (!v || !v->isModified())
        return true;
    m_tabs->setCurrentWidget(v);
    QMessageBox box(this);
    box.setIcon(QMessageBox::Question);
    box.setWindowTitle(tr("Unsaved changes"));
    box.setText(tr("Save changes to \"%1\"?").arg(Vault::titleOf(v->path())));
    box.setInformativeText(tr("Your changes will be lost if you don't save them."));
    box.setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    box.setDefaultButton(QMessageBox::Save);
    switch (box.exec()) {
    case QMessageBox::Save:
        if (!v->save()) {
            QMessageBox::warning(this, tr("Could not save"),
                                 tr("\"%1\" could not be written.").arg(QDir::toNativeSeparators(v->path())));
            return false;
        }
        return true;
    case QMessageBox::Discard:
        return true;
    default:
        return false;
    }
}

bool MainWindow::maybeSaveAll()
{
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (!maybeSave(qobject_cast<NoteView *>(m_tabs->widget(i))))
            return false;
    }
    return true;
}

void MainWindow::cycleTab(int delta)
{
    const int n = m_tabs->count();
    if (n < 2)
        return;
    m_tabs->setCurrentIndex((m_tabs->currentIndex() + delta + n) % n);
    if (auto *v = currentView())
        v->focusEditor();
}

void MainWindow::cycleMode()
{
    switch (m_mode) {
    case NoteView::Mode::Split:       m_mode = NoteView::Mode::EditorOnly;  break;
    case NoteView::Mode::EditorOnly:  m_mode = NoteView::Mode::PreviewOnly; break;
    case NoteView::Mode::PreviewOnly: m_mode = NoteView::Mode::Split;       break;
    }
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (auto *v = qobject_cast<NoteView *>(m_tabs->widget(i)))
            v->setMode(m_mode);
    }
}

void MainWindow::setTheme(bool dark)
{
    m_dark = dark;
    QSettings().setValue(QStringLiteral("dark"), dark);
    QApplication::setPalette(makePalette(dark));
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (auto *v = qobject_cast<NoteView *>(m_tabs->widget(i)))
            v->applyTheme(dark);
    }
}

// ---------- UI state ----------

void MainWindow::updateCentral()
{
    const bool hasVault = !m_vault.root().isEmpty();
    const bool hasTabs = m_tabs->count() > 0;
    m_stack->setCurrentWidget(hasTabs ? static_cast<QWidget *>(m_tabs) : m_empty);

    m_emptyTitle->setText(hasVault ? tr("No note open") : tr("No vault selected"));
    m_emptyHint->setText(hasVault
        ? tr("Pick a note in the sidebar, or press Ctrl+O to search, Ctrl+N for a new note.")
        : tr("A vault is just a folder on your computer where your notes live. "
             "Pick one below, or click the vault button in the top-left corner."));
    m_emptyOpen->setVisible(!hasVault);
    m_emptyCreate->setVisible(!hasVault);
    if (!hasVault)
        setVaultButton(tr("Select vault"), tr("Click to choose a vault"));
    updateStatus();
}

void MainWindow::setVaultButton(const QString &name, const QString &tooltip)
{
    m_vaultName->setText(name);
    m_vaultBtn->setToolTip(tooltip);
}

void MainWindow::refreshBacklinks()
{
    m_backlinks->clear();
    NoteView *v = currentView();
    if (!v)
        return;
    for (const QString &path : m_vault.backlinksFor(v->path())) {
        auto *item = new QListWidgetItem(Vault::titleOf(path));
        item->setToolTip(m_vault.relativePath(path));
        item->setData(Qt::UserRole, path);
        m_backlinks->addItem(item);
    }
    if (!m_backlinks->count()) {
        auto *item = new QListWidgetItem(tr("No backlinks"));
        item->setFlags(Qt::NoItemFlags);
        m_backlinks->addItem(item);
    }
}

void MainWindow::updateStatus()
{
    NoteView *v = currentView();
    m_words->setText(v ? tr("%1 words").arg(v->wordCount()) : QString());
}

void MainWindow::updateTabTitle(NoteView *view)
{
    const int idx = m_tabs->indexOf(view);
    if (idx < 0)
        return;
    m_tabs->setTabText(idx, Vault::titleOf(view->path())
                                + (view->isModified() ? QStringLiteral(" •") : QString()));
}

void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    // Pick up changes made outside the app (git pull, file manager, ...)
    if (event->type() == QEvent::ActivationChange && isActiveWindow() && !m_vault.root().isEmpty()) {
        m_vault.rescan();
        m_nav->refresh();
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!maybeSaveAll()) {                // user pressed Cancel: stay open
        event->ignore();
        return;
    }
    QSettings s;
    s.setValue(QStringLiteral("geometry"), saveGeometry());
    s.setValue(QStringLiteral("state"), saveState());
    event->accept();
}
