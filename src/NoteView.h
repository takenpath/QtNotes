#pragma once

#include <QSplitter>

class QPlainTextEdit;
class QTextBrowser;
class QTimer;
class MarkdownHighlighter;

// One open note: a markdown editor on the left, a rendered preview on the right.
class NoteView : public QSplitter
{
    Q_OBJECT
public:
    enum class Mode { Split, EditorOnly, PreviewOnly };

    explicit NoteView(const QString &path, bool dark, QWidget *parent = nullptr);

    QString path() const { return m_path; }
    bool isModified() const;
    bool save();
    int wordCount() const;
    void setMode(Mode mode);
    void setAutosave(bool on);
    void applyTheme(bool dark);
    void focusEditor();

signals:
    void modifiedChanged(bool modified);
    void linkActivated(const QString &name);
    void saved(const QString &path);
    void textEdited();

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    void renderPreview();

    QString m_path;
    Mode m_mode = Mode::Split;
    bool m_autosave = false;
    QPlainTextEdit *m_editor = nullptr;
    QTextBrowser *m_preview = nullptr;
    MarkdownHighlighter *m_highlighter = nullptr;
    QTimer *m_previewTimer = nullptr;
    QTimer *m_saveTimer = nullptr;
};
