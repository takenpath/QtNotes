#pragma once

#include "NoteView.h"
#include "Settings.h"
#include "Vault.h"

#include <QMainWindow>

class Navigator;
class QLabel;
class QDockWidget;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTabWidget;
class QToolBar;
class QToolButton;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(const QString &vaultDir = QString());

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void buildUi();
    void buildMenus();
    void buildRibbon();
    void updateRibbonIcons();

    // vaults
    void showVaultMenu();
    void chooseVault();
    void createVault();
    void openVault(const QString &dir);
    void rememberVault(const QString &dir);
    QStringList knownVaults() const;
    void createWelcomeNote();

    // notes & folders
    void openNote(const QString &path);
    void openLink(const QString &name);
    void newNote();
    void newFolder();
    void openPreferences();
    void applyPreferences(const Settings::Values &v);
    void applyToViews();
    void setViewMode(NoteView::Mode mode);
    ViewOptions viewOptions() const;
    void quickSwitcher();
    void renameEntry(const QString &path);            // asks for a name
    bool renameTo(const QString &path, const QString &newName);
    void duplicateEntry(const QString &path);
    void deleteEntry(const QString &path);
    bool saveViewsUnder(const QString &path);         // Save/Discard/Cancel for open notes at/under path
    void closeTab(int index);
    void cycleTab(int delta);
    bool maybeSave(NoteView *view);     // asks Save / Discard / Cancel; false = cancelled
    bool maybeSaveAll();
    void removeTabAt(int index);
    void cycleMode();
    void setTheme(bool dark);

    void setVaultButton(const QString &name, const QString &tooltip);
    void updateCentral();
    void refreshBacklinks();
    void updateStatus();
    void updateTabTitle(NoteView *view);

    NoteView *currentView() const;
    NoteView *viewForPath(const QString &path) const;

    Vault m_vault;
    Navigator *m_nav = nullptr;
    QToolButton *m_vaultBtn = nullptr;
    QLabel *m_vaultName = nullptr;
    QStackedWidget *m_stack = nullptr;
    QTabWidget *m_tabs = nullptr;
    QWidget *m_empty = nullptr;
    QLabel *m_emptyTitle = nullptr;
    QLabel *m_emptyHint = nullptr;
    QWidget *m_emptyCards = nullptr;
    QListWidget *m_backlinks = nullptr;
    QLabel *m_words = nullptr;

    Settings::Values m_cfg;
    NoteView::Mode m_mode = NoteView::Mode::EditorOnly;
    QAction *m_darkAct = nullptr;
    QAction *m_lightAct = nullptr;
    QAction *m_autosaveAct = nullptr;
    QAction *m_sideAct = nullptr;
    QAction *m_ribbonNote = nullptr;
    QAction *m_ribbonFolder = nullptr;
    QAction *m_ribbonFind = nullptr;
    QToolBar *m_ribbon = nullptr;
    QDockWidget *m_files = nullptr;
    QAction *m_modeActs[3] = {nullptr, nullptr, nullptr};   // editor only, split, preview only
};
