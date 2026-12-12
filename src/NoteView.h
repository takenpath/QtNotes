#pragma once

#include <QSplitter>

class QLineEdit;
class QPlainTextEdit;
class QTextBrowser;
class QTimer;
class MarkdownHighlighter;

struct ViewOptions {
    QString fontFamily;          // "" = system monospace
    int fontSize = 11;
    int previewSize = 12;
    bool wrap = true;
    int tabWidth = 4;
    bool autosave = false;
    int autosaveMs = 1000;
    int contentWidth = 760;      // centered text column in px, 0 = full width
    bool showTitle = true;       // note title above the text
};

// One open note: a markdown editor on the left, a rendered preview on the right.
class NoteView : public QSplitter
{
    Q_OBJECT
public:
    enum class Mode { Split, EditorOnly, PreviewOnly };

    explicit NoteView(const QString &path, bool dark, QWidget *parent = nullptr);

    QString path() const { return m_path; }
    void setPath(const QString &path);       // after a rename/move
    void resetTitle();                       // put the file name back into the title box
    void reloadFromDisk();                   // only call when there are no unsaved edits
    bool isModified() const;
    bool save();
    int wordCount() const;
    void setMode(Mode mode);
    void applyOptions(const ViewOptions &options);
    void applyTheme(bool dark);
    void focusEditor();

signals:
    void modifiedChanged(bool modified);
    void linkActivated(const QString &name);
    void saved(const QString &path);
    void textEdited();
    void renameRequested(const QString &newName);   // the title was edited

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    void renderPreview();
    void updateMargins();

    QString m_path;
    Mode m_mode = Mode::EditorOnly;
    bool m_autosave = false;
    QWidget *m_editPane = nullptr;
    QLineEdit *m_title = nullptr;
    int m_contentWidth = 760;
    bool m_renaming = false;
    QPlainTextEdit *m_editor = nullptr;
    QTextBrowser *m_preview = nullptr;
    MarkdownHighlighter *m_highlighter = nullptr;
    QTimer *m_previewTimer = nullptr;
    QTimer *m_saveTimer = nullptr;
};
