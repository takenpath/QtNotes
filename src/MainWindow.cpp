#include "MainWindow.h"

#include "Icons.h"
#include "Navigator.h"
#include "PreferencesDialog.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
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
#include <QTextStream>
#include <QTabWidget>
#include <QToolBar>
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

// settings value (0 split, 1 editor only, 2 preview only) -> layout mode
NoteView::Mode modeFromSetting(int v)
{
    switch (v) {
    case 0:  return NoteView::Mode::Split;
    case 2:  return NoteView::Mode::PreviewOnly;
    default: return NoteView::Mode::EditorOnly;
    }
}

int modeIndex(NoteView::Mode m)            // index into MainWindow::m_modeActs
{
    switch (m) {
    case NoteView::Mode::EditorOnly:  return 0;
    case NoteView::Mode::Split:       return 1;
    case NoteView::Mode::PreviewOnly: return 2;
    }
    return 0;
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
    m_cfg = Settings::load();
    m_mode = modeFromSetting(m_cfg.viewMode);       // preview is off by default

    buildUi();
    buildMenus();
    buildRibbon();
    setTheme(m_cfg.dark);
    m_nav->setShowNumbers(m_cfg.showNumbers);

    restoreGeometry(s.value(QStringLiteral("geometry")).toByteArray());
    restoreState(s.value(QStringLiteral("state")).toByteArray());

    // The app always opens first. A vault is reopened only if one was used before
    // (or passed on the command line); otherwise you pick one from the sidebar.
    QString dir = vaultDir;
    if (dir.isEmpty() && m_cfg.reopenLastVault)
        dir = s.value(QStringLiteral("vault")).toString();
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
    auto makeCard = [this](const QString &title, const QString &desc, const QString &button,
                           void (MainWindow::*slot)()) {
        auto *card = new QFrame;
        card->setFrameShape(QFrame::StyledPanel);
        card->setFixedWidth(260);
        auto *cl = new QVBoxLayout(card);
        auto *t = new QLabel(title);
        QFont f = t->font();
        f.setBold(true);
        f.setPointSize(f.pointSize() + 2);
        t->setFont(f);
        auto *d = new QLabel(desc);
        d->setWordWrap(true);
        d->setAlignment(Qt::AlignTop);
        auto *b = new QPushButton(button);
        connect(b, &QPushButton::clicked, this, slot);
        cl->addWidget(t);
        cl->addWidget(d, 1);
        cl->addWidget(b);
        return card;
    };
    m_emptyCards = new QWidget;
    auto *cards = new QHBoxLayout(m_emptyCards);
    cards->addStretch();
    cards->addWidget(makeCard(tr("Create new vault"),
                              tr("Make a brand-new, empty folder for your notes."),
                              tr("Create vault…"), &MainWindow::createVault));
    cards->addWidget(makeCard(tr("Open existing folder"),
                              tr("Use a folder you already have, for example one that already contains markdown files."),
                              tr("Select folder…"), &MainWindow::chooseVault));
    cards->addStretch();
    el->addStretch();
    el->addWidget(m_emptyTitle);
    el->addWidget(m_emptyHint);
    el->addSpacing(12);
    el->addWidget(m_emptyCards);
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
    connect(m_nav, &Navigator::openInNewTabRequested, this, &MainWindow::openNote);
    connect(m_nav, &Navigator::renameRequested, this, &MainWindow::renameEntry);
    connect(m_nav, &Navigator::duplicateRequested, this, &MainWindow::duplicateEntry);
    connect(m_nav, &Navigator::deleteRequested, this, &MainWindow::deleteEntry);

    sl->addWidget(m_vaultBtn);
    sl->addWidget(m_nav, 1);

    auto *files = new QDockWidget(tr("Files"), this);
    files->setObjectName(QStringLiteral("filesDock"));
    files->setTitleBarWidget(new QWidget);          // no title bar; toggle with Ctrl+B
    files->setWidget(side);
    files->setMinimumWidth(190);
    addDockWidget(Qt::LeftDockWidgetArea, files);
    m_files = files;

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
    file->addAction(tr("&Quick Switcher…"), QKeySequence(Qt::CTRL | Qt::Key_O), this, &MainWindow::quickSwitcher);
    file->addSeparator();
    file->addAction(tr("S&witch Vault…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O), this, &MainWindow::showVaultMenu);
    file->addAction(tr("Create New &Vault…"), this, &MainWindow::createVault);
    file->addAction(tr("Open E&xisting Folder as Vault…"), this, &MainWindow::chooseVault);
    file->addAction(tr("&Save"), QKeySequence::Save, this, [this] {
        if (auto *v = currentView())
            v->save();
    });
    m_autosaveAct = file->addAction(tr("&Autosave"));
    m_autosaveAct->setCheckable(true);
    m_autosaveAct->setChecked(m_cfg.autosave);
    connect(m_autosaveAct, &QAction::toggled, this, [this](bool on) {
        m_cfg.autosave = on;
        Settings::save(m_cfg);
        applyToViews();
    });
    file->addAction(tr("&Close Tab"), QKeySequence::Close, this, [this] {
        if (m_tabs->count())
            closeTab(m_tabs->currentIndex());
    });
    file->addSeparator();
    file->addAction(tr("&Preferences…"), QKeySequence(Qt::CTRL | Qt::Key_Comma), this, &MainWindow::openPreferences);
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
    QMenu *layout = view->addMenu(tr("Layout"));
    auto *layoutGroup = new QActionGroup(this);
    const struct { const char *label; NoteView::Mode mode; } layouts[] = {
        {QT_TR_NOOP("Editor only"), NoteView::Mode::EditorOnly},
        {QT_TR_NOOP("Editor and preview"), NoteView::Mode::Split},
        {QT_TR_NOOP("Preview only"), NoteView::Mode::PreviewOnly},
    };
    for (const auto &l : layouts) {
        QAction *a = layout->addAction(tr(l.label));
        a->setCheckable(true);
        a->setChecked(m_mode == l.mode);
        layoutGroup->addAction(a);
        m_modeActs[modeIndex(l.mode)] = a;
        const NoteView::Mode mode = l.mode;
        connect(a, &QAction::triggered, this, [this, mode] { setViewMode(mode); });
    }
    view->addSeparator();
    m_sideAct = new QAction(tr("Collapse sidebar"), this);
    m_sideAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_B));
    m_sideAct->setToolTip(tr("Collapse sidebar"));
    connect(m_sideAct, &QAction::triggered, this, [this] { m_files->setVisible(!m_files->isVisible()); });
    view->addAction(m_sideAct);
    for (auto *dock : findChildren<QDockWidget *>()) {
        if (dock->objectName() != QLatin1String("filesDock"))
            view->addAction(dock->toggleViewAction());
    }
    view->addSeparator();
    QMenu *theme = view->addMenu(tr("Theme"));
    auto *group = new QActionGroup(this);
    m_darkAct = theme->addAction(tr("Dark"));
    m_lightAct = theme->addAction(tr("Light"));
    for (QAction *a : {m_darkAct, m_lightAct}) {
        a->setCheckable(true);
        group->addAction(a);
    }
    m_darkAct->setChecked(m_cfg.dark);
    m_lightAct->setChecked(!m_cfg.dark);
    connect(m_darkAct, &QAction::triggered, this, [this] { setTheme(true); });
    connect(m_lightAct, &QAction::triggered, this, [this] { setTheme(false); });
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
    menu.addSection(tr("Your vaults"));
    const QStringList vaults = knownVaults();
    for (const QString &dir : vaults) {
        QAction *a = menu.addAction(QFileInfo(dir).fileName());
        a->setCheckable(true);
        a->setChecked(QDir::cleanPath(dir) == m_vault.root());
        connect(a, &QAction::triggered, this, [this, dir] { openVault(dir); });
    }
    if (vaults.isEmpty())
        menu.addAction(tr("(no vaults yet)"))->setEnabled(false);
    menu.addSection(tr("Add a vault"));
    menu.addAction(tr("Create new vault…"), this, &MainWindow::createVault);
    menu.addAction(tr("Open existing folder…"), this, &MainWindow::chooseVault);
    menu.exec(m_vaultBtn->mapToGlobal(QPoint(0, m_vaultBtn->height())));
}

// "Select folder": use a folder that already exists.
void MainWindow::chooseVault()
{
    const QString start = m_vault.root().isEmpty() ? QDir::homePath() : QFileInfo(m_vault.root()).absolutePath();
    const QString dir = QFileDialog::getExistingDirectory(
        this, tr("Select an existing folder to use as a vault"), start);
    if (!dir.isEmpty())
        openVault(dir);
}

// "Create": make a new, empty vault folder (name + location).
void MainWindow::createVault()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Create new vault"));
    dlg.setMinimumWidth(460);
    auto *form = new QFormLayout;
    auto *name = new QLineEdit(QStringLiteral("Notes"));
    auto *location = new QLineEdit(QDir::homePath());
    auto *browse = new QPushButton(tr("Browse…"));
    auto *locRow = new QHBoxLayout;
    locRow->addWidget(location, 1);
    locRow->addWidget(browse);
    auto *result = new QLabel;
    result->setWordWrap(true);
    form->addRow(tr("Vault name"), name);
    form->addRow(tr("Location"), locRow);
    form->addRow(QString(), result);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    QPushButton *create = buttons->addButton(tr("Create"), QDialogButtonBox::AcceptRole);
    auto *lay = new QVBoxLayout(&dlg);
    lay->addLayout(form);
    lay->addWidget(buttons);

    auto update = [&] {
        const QString clean = Vault::sanitizeName(name->text());
        const QString path = QDir(location->text()).filePath(clean);
        create->setEnabled(!clean.isEmpty() && !location->text().trimmed().isEmpty());
        result->setText(tr("A new folder will be created at:\n%1").arg(QDir::toNativeSeparators(path)));
    };
    connect(name, &QLineEdit::textChanged, &dlg, update);
    connect(location, &QLineEdit::textChanged, &dlg, update);
    connect(browse, &QPushButton::clicked, &dlg, [&] {
        const QString d = QFileDialog::getExistingDirectory(&dlg, tr("Choose where to create the vault"), location->text());
        if (!d.isEmpty())
            location->setText(d);
    });
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    update();

    while (dlg.exec() == QDialog::Accepted) {
        const QString path = QDir(location->text()).filePath(Vault::sanitizeName(name->text()));
        if (QDir(path).exists()) {
            QMessageBox::warning(this, tr("Folder already exists"),
                                 tr("A folder with this name already exists there.\n"
                                    "Pick another name, or use \"Open existing folder\" to use it as a vault."));
            continue;
        }
        if (!QDir().mkpath(path)) {
            QMessageBox::warning(this, tr("Could not create vault"),
                                 tr("The folder could not be created. Check the location and your permissions."));
            continue;
        }
        openVault(path);
        return;
    }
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
- Right-click a file or folder in the sidebar to rename, copy, pin, delete or open it in a new tab.
- The note title above the text is editable: change it to rename the note.
- **Ctrl+1…9**: at the vault root this opens the Nth *folder*; inside a folder it opens the Nth *note*.
- **Ctrl+0** (or Backspace in the list) goes to the parent folder.
- **Ctrl+Tab** / **Ctrl+Shift+Tab** switch between open notes.
- **Ctrl+N** new note, **Ctrl+Shift+N** new folder, **Ctrl+O** quick switcher, **Ctrl+D** daily note.
- **Ctrl+E** cycles editor only / editor + preview / preview only (the preview is off by default). **Ctrl+B** (or the first icon on the left edge) collapses the sidebar.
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

    auto *view = new NoteView(path, m_cfg.dark);
    view->setMode(m_mode);
    view->applyOptions(viewOptions());
    connect(view, &NoteView::linkActivated, this, &MainWindow::openLink);
    connect(view, &NoteView::modifiedChanged, this, [this, view] { updateTabTitle(view); });
    connect(view, &NoteView::saved, this, [this](const QString &p) { m_vault.updateFile(p); });
    connect(view, &NoteView::textEdited, this, &MainWindow::updateStatus);
    connect(view, &NoteView::renameRequested, this, [this, view](const QString &name) {
        if (!renameTo(view->path(), name))
            view->resetTitle();
    });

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
    case NoteView::Mode::EditorOnly:  setViewMode(NoteView::Mode::Split);       break;
    case NoteView::Mode::Split:       setViewMode(NoteView::Mode::PreviewOnly); break;
    case NoteView::Mode::PreviewOnly: setViewMode(NoteView::Mode::EditorOnly);  break;
    }
}

void MainWindow::setViewMode(NoteView::Mode mode)
{
    m_mode = mode;
    if (QAction *a = m_modeActs[modeIndex(mode)])
        a->setChecked(true);
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (auto *v = qobject_cast<NoteView *>(m_tabs->widget(i)))
            v->setMode(mode);
    }
}

void MainWindow::setTheme(bool dark)
{
    m_cfg.dark = dark;
    Settings::save(m_cfg);
    QApplication::setPalette(makePalette(dark));
    m_nav->setDark(dark);
    updateRibbonIcons();
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (auto *v = qobject_cast<NoteView *>(m_tabs->widget(i)))
            v->applyTheme(dark);
    }
}

ViewOptions MainWindow::viewOptions() const
{
    ViewOptions o;
    o.fontFamily = m_cfg.editorFont;
    o.fontSize = m_cfg.editorFontSize;
    o.previewSize = m_cfg.previewFontSize;
    o.wrap = m_cfg.wrap;
    o.tabWidth = m_cfg.tabWidth;
    o.contentWidth = m_cfg.contentWidth;
    o.showTitle = m_cfg.showTitle;
    o.autosave = m_cfg.autosave;
    o.autosaveMs = m_cfg.autosaveSeconds * 1000;
    return o;
}

void MainWindow::applyToViews()
{
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (auto *v = qobject_cast<NoteView *>(m_tabs->widget(i)))
            v->applyOptions(viewOptions());
    }
}

void MainWindow::openPreferences()
{
    PreferencesDialog dlg(m_cfg, this);
    if (dlg.exec() == QDialog::Accepted)
        applyPreferences(dlg.values());
}

void MainWindow::applyPreferences(const Settings::Values &v)
{
    const bool layoutChanged = v.viewMode != m_cfg.viewMode;
    m_cfg = v;
    Settings::save(m_cfg);

    setTheme(m_cfg.dark);
    m_darkAct->setChecked(m_cfg.dark);
    m_lightAct->setChecked(!m_cfg.dark);
    m_autosaveAct->setChecked(m_cfg.autosave);
    m_nav->setShowNumbers(m_cfg.showNumbers);
    applyToViews();
    if (layoutChanged)
        setViewMode(modeFromSetting(m_cfg.viewMode));
}

// ---------- ribbon (icon strip on the left edge) ----------

void MainWindow::buildRibbon()
{
    m_ribbon = new QToolBar(tr("Ribbon"), this);
    m_ribbon->setObjectName(QStringLiteral("ribbon"));
    m_ribbon->setMovable(false);
    m_ribbon->setFloatable(false);
    m_ribbon->setIconSize(QSize(22, 22));
    m_ribbon->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_ribbon->setContextMenuPolicy(Qt::PreventContextMenu);
    addToolBar(Qt::LeftToolBarArea, m_ribbon);

    m_ribbonNote = new QAction(tr("New note"), this);
    m_ribbonNote->setToolTip(tr("New note (Ctrl+N)"));
    connect(m_ribbonNote, &QAction::triggered, this, &MainWindow::newNote);
    m_ribbonFolder = new QAction(tr("New folder"), this);
    m_ribbonFolder->setToolTip(tr("New folder (Ctrl+Shift+N)"));
    connect(m_ribbonFolder, &QAction::triggered, this, &MainWindow::newFolder);
    m_ribbonFind = new QAction(tr("Quick switcher"), this);
    m_ribbonFind->setToolTip(tr("Quick switcher (Ctrl+O)"));
    connect(m_ribbonFind, &QAction::triggered, this, &MainWindow::quickSwitcher);

    m_ribbon->addAction(m_sideAct);
    m_ribbon->addSeparator();
    m_ribbon->addAction(m_ribbonNote);
    m_ribbon->addAction(m_ribbonFolder);
    m_ribbon->addAction(m_ribbonFind);

    // the first button reads "Collapse sidebar" or "Expand sidebar"
    connect(m_files, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        m_sideAct->setText(visible ? tr("Collapse sidebar") : tr("Expand sidebar"));
        m_sideAct->setToolTip(m_sideAct->text() + QStringLiteral(" (Ctrl+B)"));
    });
}

void MainWindow::updateRibbonIcons()
{
    if (!m_ribbon)
        return;
    // taken from the theme palette directly (the widget's own palette may not be updated yet)
    const QColor c = makePalette(m_cfg.dark).color(QPalette::WindowText);
    m_sideAct->setIcon(Icons::sidebar(c));
    m_ribbonNote->setIcon(Icons::newNote(c));
    m_ribbonFolder->setIcon(Icons::newFolder(c));
    m_ribbonFind->setIcon(Icons::search(c));
}

// ---------- rename / copy / delete ----------

bool MainWindow::saveViewsUnder(const QString &path)
{
    const QString p = QDir::cleanPath(path);
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto *v = qobject_cast<NoteView *>(m_tabs->widget(i));
        if (!v)
            continue;
        const QString vp = QDir::cleanPath(v->path());
        if ((vp == p || vp.startsWith(p + QLatin1Char('/'))) && !maybeSave(v))
            return false;
    }
    return true;
}

void MainWindow::renameEntry(const QString &path)
{
    const QFileInfo fi(path);
    const bool isDir = fi.isDir();
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Rename"),
                                               isDir ? tr("Folder name:") : tr("Note name:"),
                                               QLineEdit::Normal,
                                               isDir ? fi.fileName() : fi.completeBaseName(), &ok);
    if (ok)
        renameTo(path, name);
}

// Renames a note or folder on disk, keeping open tabs, pins and [[links]] in sync.
bool MainWindow::renameTo(const QString &path, const QString &rawName)
{
    const QFileInfo fi(path);
    const bool isDir = fi.isDir();
    const QString oldName = isDir ? fi.fileName() : fi.completeBaseName();
    const QString name = Vault::sanitizeName(rawName);
    if (name.isEmpty())
        return false;
    if (name == oldName)
        return true;

    const QString oldPath = QDir::cleanPath(path);
    const QString newPath = QDir::cleanPath(QDir(fi.absolutePath()).filePath(isDir ? name : name + QStringLiteral(".md")));
    if (QFileInfo::exists(newPath) && newPath.compare(oldPath, Qt::CaseInsensitive) != 0) {
        QMessageBox::warning(this, tr("Name already used"),
                             tr("There is already an item called \"%1\" in this folder.").arg(name));
        return false;
    }
    if (!saveViewsUnder(oldPath))
        return false;

    const bool ok = isDir ? QDir().rename(oldPath, newPath) : QFile::rename(oldPath, newPath);
    if (!ok) {
        QMessageBox::warning(this, tr("Could not rename"), tr("The item could not be renamed."));
        return false;
    }

    // notes with unsaved edits are left alone (they keep their old links)
    QStringList modified;
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto *v = qobject_cast<NoteView *>(m_tabs->widget(i));
        if (v && v->isModified())
            modified << v->path();
    }

    // open tabs follow the renamed item
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto *v = qobject_cast<NoteView *>(m_tabs->widget(i));
        if (!v)
            continue;
        const QString vp = QDir::cleanPath(v->path());
        if (vp == oldPath || vp.startsWith(oldPath + QLatin1Char('/'))) {
            v->setPath(newPath + vp.mid(oldPath.size()));
            m_tabs->setTabText(i, Vault::titleOf(v->path()));
        }
    }

    // other notes that link to a renamed note get their [[links]] updated
    if (!isDir) {
        const QStringList changed = m_vault.rewriteLinks(oldName, name, modified, oldPath);
        for (const QString &c : changed) {
            if (NoteView *v = viewForPath(c))
                v->reloadFromDisk();
        }
    }

    m_nav->pathChanged(oldPath, newPath);
    m_vault.rescan();
    m_nav->refresh();
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (auto *v = qobject_cast<NoteView *>(m_tabs->widget(i)))
            m_tabs->setTabToolTip(i, m_vault.relativePath(v->path()));
    }
    if (NoteView *cur = currentView())
        m_nav->setActivePath(cur->path());
    refreshBacklinks();
    return true;
}

namespace {

QString uniqueCopyPath(const QFileInfo &fi)
{
    const bool dir = fi.isDir();
    const QString base = dir ? fi.fileName() : fi.completeBaseName();
    const QString suffix = dir ? QString() : QStringLiteral(".md");
    const QDir parent(fi.absolutePath());
    for (int n = 1;; ++n) {
        const QString name = base + (n == 1 ? QStringLiteral(" copy") : QStringLiteral(" copy %1").arg(n));
        const QString candidate = parent.filePath(name + suffix);
        if (!QFileInfo::exists(candidate))
            return candidate;
    }
}

bool copyDir(const QString &src, const QString &dst)
{
    if (!QDir().mkpath(dst))
        return false;
    const auto entries = QDir(src).entryInfoList(
        QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::NoSymLinks);
    for (const QFileInfo &e : entries) {
        const QString to = QDir(dst).filePath(e.fileName());
        if (e.isDir()) {
            if (!copyDir(e.absoluteFilePath(), to))
                return false;
        } else if (!QFile::copy(e.absoluteFilePath(), to)) {
            return false;
        }
    }
    return true;
}

} // namespace

void MainWindow::duplicateEntry(const QString &path)
{
    if (!saveViewsUnder(path))            // copy what is on disk, so ask about unsaved edits first
        return;
    const QFileInfo fi(path);
    const QString target = uniqueCopyPath(fi);
    const bool ok = fi.isDir() ? copyDir(path, target) : QFile::copy(path, target);
    if (!ok) {
        QMessageBox::warning(this, tr("Could not copy"), tr("The copy could not be created."));
        return;
    }
    m_vault.rescan();
    m_nav->refresh();
}

void MainWindow::deleteEntry(const QString &path)
{
    const QFileInfo fi(path);
    const bool isDir = fi.isDir();
    const QString label = isDir ? fi.fileName() : fi.completeBaseName();

    QMessageBox box(this);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(tr("Delete"));
    box.setText(tr("Delete \"%1\"?").arg(label));
    box.setInformativeText(isDir ? tr("The folder and everything in it will be moved to the trash.")
                                 : tr("The note will be moved to the trash."));
    QPushButton *del = box.addButton(tr("Delete"), QMessageBox::DestructiveRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() != del)
        return;

    bool removed = QFile::moveToTrash(path);
    if (!removed) {
        const auto answer = QMessageBox::question(
            this, tr("No trash available"),
            tr("\"%1\" could not be moved to the trash. Delete it permanently?").arg(label),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
        if (answer != QMessageBox::Yes)
            return;
        removed = isDir ? QDir(path).removeRecursively() : QFile::remove(path);
        if (!removed) {
            QMessageBox::warning(this, tr("Could not delete"), tr("The item could not be deleted."));
            return;
        }
    }

    // close tabs of deleted notes (their content is gone, nothing to save)
    const QString p = QDir::cleanPath(path);
    for (int i = m_tabs->count() - 1; i >= 0; --i) {
        auto *v = qobject_cast<NoteView *>(m_tabs->widget(i));
        const QString vp = v ? QDir::cleanPath(v->path()) : QString();
        if (v && (vp == p || vp.startsWith(p + QLatin1Char('/'))))
            removeTabAt(i);
    }
    m_nav->pathRemoved(path);
    m_vault.rescan();
    m_nav->refresh();
    updateCentral();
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
    m_emptyCards->setVisible(!hasVault);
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
