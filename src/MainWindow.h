#pragma once

#include "NoteView.h"
#include "Vault.h"

#include <QMainWindow>

class Navigator;
class QLabel;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTabWidget;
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
    void openDailyNote();
    void quickSwitcher();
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
    QPushButton *m_emptyOpen = nullptr;
    QPushButton *m_emptyCreate = nullptr;
    QListWidget *m_backlinks = nullptr;
    QLabel *m_words = nullptr;

    NoteView::Mode m_mode = NoteView::Mode::Split;
    bool m_dark = true;
    bool m_autosave = false;
};
