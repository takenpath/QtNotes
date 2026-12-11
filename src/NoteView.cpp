#include "NoteView.h"

#include "MarkdownHighlighter.h"

#include <QDesktopServices>
#include <QFile>
#include <QFontDatabase>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>

namespace {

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

    m_editor = new QPlainTextEdit;
    m_preview = new QTextBrowser;
    addWidget(m_editor);
    addWidget(m_preview);
    setStretchFactor(0, 1);
    setStretchFactor(1, 1);

    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    mono.setPointSize(11);
    m_editor->setFont(mono);
    m_editor->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    m_editor->setTabStopDistance(4 * QFontMetricsF(mono).horizontalAdvance(QLatin1Char(' ')));
    m_editor->setFrameShape(QFrame::NoFrame);
    m_editor->document()->setDocumentMargin(20);

    QFont body = m_preview->font();
    body.setPointSize(12);
    m_preview->setFont(body);
    m_preview->setFrameShape(QFrame::NoFrame);
    m_preview->setOpenLinks(false);
    m_preview->document()->setDocumentMargin(20);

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
    m_editor->setVisible(mode != Mode::PreviewOnly);
    m_preview->setVisible(mode != Mode::EditorOnly);
    renderPreview();
}

void NoteView::setAutosave(bool on)
{
    m_autosave = on;
    if (!on)
        m_saveTimer->stop();
    else if (isModified())
        m_saveTimer->start();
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
