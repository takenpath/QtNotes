#pragma once

#include <QSet>
#include <QWidget>

class QLabel;
class QPushButton;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

// Sidebar file tree. All folders stay visible; clicking a folder expands it and makes it
// the "current folder" (where new notes/folders are created). Numbers shown next to items:
//   - current folder is the vault root:  top-level FOLDERS are numbered 1..9
//   - current folder is a sub-folder:    its NOTES are numbered 1..9
// Ctrl+1..9 activates the item with that number, Ctrl+0 goes to the parent folder.
class Navigator : public QWidget
{
    Q_OBJECT
public:
    explicit Navigator(QWidget *parent = nullptr);

    void setVault(const QString &root);        // "" = no vault
    QString currentDir() const { return m_dir; }
    bool atRoot() const;

    void setCurrentDir(const QString &dir);    // expands and selects the folder
    void goUp();
    void refresh();                            // rebuild the tree, keeping expanded folders
    void activateNumber(int n);                // 1..9
    void setActivePath(const QString &path);   // highlights the open note, makes its folder current

signals:
    void fileActivated(const QString &path);
    void newNoteRequested();
    void newFolderRequested();

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    enum Kind { KindFolder = 1, KindFile = 2 };

    void populate(QTreeWidgetItem *parent, const QString &dir, int depth);
    QTreeWidgetItem *itemForPath(const QString &path) const;
    void expandAncestors(QTreeWidgetItem *item);
    void renumber();
    void updateHeader();
    void selectCurrent();
    void activateItem(QTreeWidgetItem *item);

    QString m_root;
    QString m_dir;
    QString m_active;
    QLabel *m_path = nullptr;
    QToolButton *m_up = nullptr;
    QPushButton *m_newNote = nullptr;
    QPushButton *m_newFolder = nullptr;
    QTreeWidget *m_tree = nullptr;
};
