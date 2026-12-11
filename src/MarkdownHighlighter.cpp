#include "MarkdownHighlighter.h"

MarkdownHighlighter::MarkdownHighlighter(QTextDocument *doc, bool dark)
    : QSyntaxHighlighter(doc)
{
    rebuild(dark);
}

void MarkdownHighlighter::setDark(bool dark)
{
    rebuild(dark);
    rehighlight();
}

void MarkdownHighlighter::rebuild(bool dark)
{
    struct Palette { QColor heading, bold, italic, codeFg, codeBg, link, wiki, quote, marker, tag; };
    const Palette p = dark
        ? Palette{"#61afef", "#e5c07b", "#c678dd", "#98c379", "#2c313a", "#56b6c2", "#c678dd", "#7f848e", "#d19a66", "#e06c75"}
        : Palette{"#1d4ed8", "#92400e", "#7e22ce", "#166534", "#eef2f6", "#0e7490", "#7e22ce", "#6b7280", "#c2410c", "#be123c"};

    auto fmt = [](const QColor &fg, bool bold = false, bool italic = false, bool underline = false) {
        QTextCharFormat f;
        f.setForeground(fg);
        if (bold) f.setFontWeight(QFont::Bold);
        f.setFontItalic(italic);
        f.setFontUnderline(underline);
        return f;
    };

    m_rules.clear();
    auto add = [this](const QString &pattern, const QTextCharFormat &f) {
        m_rules.append({QRegularExpression(pattern), f});
    };

    add(R"RE(^\s*([-*+]|\d+[.)])\s)RE", fmt(p.marker, true));
    add(R"RE(^\s*([-*_]\s*){3,}$)RE", fmt(p.quote));
    add(R"RE(^\s*>.*$)RE", fmt(p.quote, false, true));
    add(R"RE(^#{1,6}\s.*$)RE", fmt(p.heading, true));
    add(R"RE(\*\*[^*]+\*\*|__[^_]+__)RE", fmt(p.bold, true));
    add(R"RE((?<![*\w])\*[^*\s][^*]*\*(?!\*)|(?<![_\w])_[^_\s][^_]*_(?!_))RE", fmt(p.italic, false, true));
    add(R"RE(~~[^~]+~~)RE", fmt(p.quote));
    add(R"RE(\[[ xX]\])RE", fmt(p.marker, true));

    QTextCharFormat code = fmt(p.codeFg);
    code.setBackground(p.codeBg);
    add(R"RE(`[^`]+`)RE", code);

    add(R"RE(\[[^\]]*\]\([^)]*\))RE", fmt(p.link, false, false, true));
    add(R"RE(\[\[[^\]]+\]\])RE", fmt(p.wiki, true, false, true));
    add(R"RE((?<![\w#])#[A-Za-z][\w/-]*)RE", fmt(p.tag));

    m_codeBlock = code;
}

void MarkdownHighlighter::highlightBlock(const QString &text)
{
    static const QRegularExpression fence(QStringLiteral(R"RE(^\s*(```|~~~))RE"));
    const bool inFence = previousBlockState() == 1;
    const bool isFence = fence.match(text).hasMatch();

    if (inFence) {                       // inside or closing a fenced block
        setFormat(0, text.length(), m_codeBlock);
        setCurrentBlockState(isFence ? 0 : 1);
        return;
    }
    if (isFence) {                       // opening fence
        setFormat(0, text.length(), m_codeBlock);
        setCurrentBlockState(1);
        return;
    }

    setCurrentBlockState(0);
    for (const Rule &r : std::as_const(m_rules)) {
        auto it = r.re.globalMatch(text);
        while (it.hasNext()) {
            const auto m = it.next();
            setFormat(int(m.capturedStart()), int(m.capturedLength()), r.fmt);
        }
    }
}
