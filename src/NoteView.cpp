#include "NoteView.h"

#include "MarkdownHighlighter.h"

#include <QApplication>
#include <QDesktopServices>
#include <QFileInfo>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QTextDocument>
#include <QVBoxLayout>
#include <QFile>
#include <QFontDatabase>
#include <QMouseEvent>
#include <QAbstractScrollArea>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>

namespace {

// QAbstractScrollArea::setViewportMargins is protected; these expose it so the text can sit
// in a centered column while the scrollbar stays at the window edge (like Obsidian).
class SideMarginEdit : public QPlainTextEdit
{
public:
    using QPlainTextEdit::QPlainTextEdit;
    void setSideMargins(int l, int r) { setViewportMargins(l, 0, r, 0); }
};

class SideMarginBrowser : public QTextBrowser
{
public:
    using QTextBrowser::QTextBrowser;
    void setSideMargins(int l, int r) { setViewportMargins(l, 0, r, 0); }
};

constexpr int kDocMargin = 12;     // inner padding of the text document

const QRegularExpression &wikiRe()
{
    // [[Target]], [[Target#Heading]], [[Target|Label]]
    static const QRegularExpression re(
        QStringLiteral(R"RE(\[\[([^\]\|#]+)(#[^\]\|]*)?(?:\|([^\]]*))?\]\])RE"));
    return re;
}

// Turn [[wiki links]] into normal markdown links using a private "wiki:" scheme.
QString wikiToMarkdown(const QString &src)
{
    QString out;
    int last = 0;
    auto it = wikiRe().globalMatch(src);
    while (it.hasNext()) {
        const auto m = it.next();
        out += src.mid(last, int(m.capturedStart()) - last);
        const QString target = m.captured(1).trimmed();
        QString label = m.captured(3).trimmed();
        if (label.isEmpty())
            label = target;
        out += QStringLiteral("[%1](wiki:%2)")
                   .arg(label, QString::fromLatin1(QUrl::toPercentEncoding(target)));
        last = int(m.capturedEnd());
    }
    return out + src.mid(last);
}

QString wikiLinkAt(const QString &line, int pos)
{
    auto it = wikiRe().globalMatch(line);
    while (it.hasNext()) {
        const auto m = it.next();
        if (pos >= m.capturedStart() && pos < m.capturedEnd())
            return m.captured(1).trimmed();
    }
    return {};
}

} // namespace

NoteView::NoteView(const QString &path, bool dark, QWidget *parent)
    : QSplitter(Qt::Horizontal, parent), m_path(path)
{
    setChildrenCollapsible(false);

    // left pane: note title (like Obsidian's inline title) above the editor
    m_editPane = new QWidget;
    auto *paneLayout = new QVBoxLayout(m_editPane);
    paneLayout->setContentsMargins(0, 0, 0, 0);
    paneLayout->setSpacing(0);
    m_title = new QLineEdit;
    m_title->setFrame(false);
    m_editor = new SideMarginEdit;
    paneLayout->addWidget(m_title);
    paneLayout->addWidget(m_editor, 1);
    m_preview = new SideMarginBrowser;
    addWidget(m_editPane);
    addWidget(m_preview);
    setStretchFactor(0, 1);
    setStretchFactor(1, 1);

    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    mono.setPointSize(11);
    m_editor->setFont(mono);
    m_editor->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    m_editor->setTabStopDistance(4 * QFontMetricsF(mono).horizontalAdvance(QLatin1Char(' ')));
    m_editor->setFrameShape(QFrame::NoFrame);
    m_editor->document()->setDocumentMargin(kDocMargin);
    m_editor->setBackgroundRole(QPalette::Base);       // fills the side margins too
    m_editor->setAutoFillBackground(true);

    QFont body = m_preview->font();
    body.setPointSize(12);
    m_preview->setFont(body);
    m_preview->setFrameShape(QFrame::NoFrame);
    m_preview->setOpenLinks(false);
    m_preview->document()->setDocumentMargin(kDocMargin);
    m_preview->setBackgroundRole(QPalette::Base);
    m_preview->setAutoFillBackground(true);

    m_highlighter = new MarkdownHighlighter(m_editor->document(), dark);

    QFile file(path);
    if (file.open(QIODevice::ReadOnly))
        m_editor->setPlainText(QString::fromUtf8(file.readAll()));
    m_editor->document()->setModified(false);

    m_previewTimer = new QTimer(this);
    m_previewTimer->setSingleShot(true);
    m_previewTimer->setInterval(150);
    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(1000);

    connect(m_editor->document(), &QTextDocument::contentsChanged, this, [this] {
        m_previewTimer->start();
        if (m_autosave)
            m_saveTimer->start();
        emit textEdited();
    });
    connect(m_editor->document(), &QTextDocument::modificationChanged,
            this, &NoteView::modifiedChanged);
    connect(m_previewTimer, &QTimer::timeout, this, &NoteView::renderPreview);
    connect(m_saveTimer, &QTimer::timeout, this, [this] { save(); });
    connect(m_preview, &QTextBrowser::anchorClicked, this, [this](const QUrl &url) {
        if (url.scheme() == QLatin1String("wiki"))
            emit linkActivated(url.path());
        else
            QDesktopServices::openUrl(url);
    });
    m_editor->viewport()->installEventFilter(this);
    m_preview->viewport()->installEventFilter(this);
    m_editor->installEventFilter(this);        // resize -> recenter the text column
    m_preview->installEventFilter(this);

    // editing the title renames the note
    resetTitle();
    connect(m_title, &QLineEdit::returnPressed, this, &NoteView::focusEditor);
    connect(m_title, &QLineEdit::editingFinished, this, [this] {
        if (m_renaming)
            return;
        const QString name = m_title->text().trimmed();
        if (name == QFileInfo(m_path).completeBaseName())
            return;
        m_renaming = true;
        emit renameRequested(name);
        m_renaming = false;
    });

    updateMargins();
    renderPreview();
}

bool NoteView::isModified() const
{
    return m_editor->document()->isModified();
}

bool NoteView::save()
{
    if (!isModified())
        return true;
    QSaveFile f(m_path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(m_editor->toPlainText().toUtf8());
    if (!f.commit())
        return false;
    m_editor->document()->setModified(false);
    emit saved(m_path);
    return true;
}

int NoteView::wordCount() const
{
    return int(m_editor->toPlainText()
                   .split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts)
                   .size());
}

void NoteView::setMode(Mode mode)
{
    m_mode = mode;
    m_editPane->setVisible(mode != Mode::PreviewOnly);
    m_preview->setVisible(mode != Mode::EditorOnly);
    renderPreview();
}

void NoteView::applyOptions(const ViewOptions &o)
{
    QFont mono = o.fontFamily.isEmpty() ? QFontDatabase::systemFont(QFontDatabase::FixedFont)
                                        : QFont(o.fontFamily);
    mono.setPointSize(o.fontSize);
    m_editor->setFont(mono);
    m_editor->setTabStopDistance(o.tabWidth * QFontMetricsF(mono).horizontalAdvance(QLatin1Char(' ')));
    m_editor->setLineWrapMode(o.wrap ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);

    QFont body = m_preview->font();
    body.setPointSize(o.previewSize);
    m_preview->setFont(body);

    QFont titleFont = QApplication::font();
    titleFont.setPointSize(o.fontSize + 10);
    titleFont.setBold(true);
    m_title->setFont(titleFont);
    m_title->setVisible(o.showTitle);
    m_contentWidth = o.contentWidth;
    updateMargins();

    m_autosave = o.autosave;
    m_saveTimer->setInterval(o.autosaveMs);
    if (!m_autosave)
        m_saveTimer->stop();
    else if (isModified())
        m_saveTimer->start();
    renderPreview();
}

void NoteView::applyTheme(bool dark)
{
    m_highlighter->setDark(dark);
    renderPreview();
}

void NoteView::focusEditor()
{
    m_editor->setFocus();
}

void NoteView::setPath(const QString &path)
{
    m_path = path;
    resetTitle();
}

void NoteView::resetTitle()
{
    const QSignalBlocker block(m_title);
    m_title->setText(QFileInfo(m_path).completeBaseName());
}

void NoteView::reloadFromDisk()
{
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly))
        return;
    m_editor->setPlainText(QString::fromUtf8(file.readAll()));
    m_editor->document()->setModified(false);
    renderPreview();
}

// Keep the text in a centered column of m_contentWidth pixels (readable line length).
// Only the left/right viewport margins change, so the document itself is never touched.
void NoteView::updateMargins()
{
    auto margin = [this](QAbstractScrollArea *w) {
        const int pad = 16;
        int avail = w->width() - 2 * w->frameWidth();
        if (QScrollBar *sb = w->verticalScrollBar(); sb && sb->isVisible())
            avail -= sb->width();
        if (m_contentWidth <= 0 || avail <= m_contentWidth + 2 * pad)
            return pad;
        return (avail - m_contentWidth) / 2 - kDocMargin;
    };
    const int me = margin(m_editor);
    static_cast<SideMarginEdit *>(m_editor)->setSideMargins(me, me);
    m_title->setTextMargins(qMax(0, me + kDocMargin - 3), 18, me + kDocMargin, 4);
    const int mp = margin(m_preview);
    static_cast<SideMarginBrowser *>(m_preview)->setSideMargins(mp, mp);
}

void NoteView::renderPreview()
{
    if (m_mode == Mode::EditorOnly)
        return;
    QScrollBar *bar = m_preview->verticalScrollBar();
    const int scroll = bar->value();
    m_preview->setMarkdown(wikiToMarkdown(m_editor->toPlainText()));
    bar->setValue(scroll);
}

bool NoteView::eventFilter(QObject *obj, QEvent *ev)
{
    if (ev->type() == QEvent::Resize && (obj == m_editor || obj == m_preview))
        updateMargins();
    // Ctrl+click on a [[wiki link]] in the editor follows it.
    if (obj == m_editor->viewport() && ev->type() == QEvent::MouseButtonPress) {
        auto *me = static_cast<QMouseEvent *>(ev);
        if (me->button() == Qt::LeftButton && (me->modifiers() & Qt::ControlModifier)) {
            const QTextCursor c = m_editor->cursorForPosition(me->position().toPoint());
            const QString name = wikiLinkAt(c.block().text(), c.positionInBlock());
            if (!name.isEmpty()) {
                emit linkActivated(name);
                return true;
            }
        }
    }
    return QSplitter::eventFilter(obj, ev);
}
