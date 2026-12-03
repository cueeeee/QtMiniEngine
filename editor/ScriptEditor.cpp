#include "ScriptEditor.h"
#include <QFile>
#include <QFontDatabase>
#include <QPainter>
#include <QTextBlock>

// ------------------------------------------------------------------ 語法上色
JsHighlighter::JsHighlighter(QTextDocument* doc) : QSyntaxHighlighter(doc)
{
    auto fmt = [](const QColor& c, bool bold = false) {
        QTextCharFormat f;
        f.setForeground(c);
        if (bold)
            f.setFontWeight(QFont::Bold);
        return f;
    };
    const QStringList keywords = {"var", "let", "const", "function", "return", "if", "else", "for", "while",
                                  "do", "break", "continue", "new", "this", "true", "false", "null",
                                  "undefined", "typeof", "switch", "case", "default", "in", "of"};
    for (const QString& k : keywords)
        m_rules.append({QRegularExpression("\\b" + k + "\\b"), fmt(QColor(198, 120, 221), true)});
    const QStringList api = {"Input", "Debug", "Time", "Scene", "Game", "Mathf", "Math", "console"};
    for (const QString& k : api)
        m_rules.append({QRegularExpression("\\b" + k + "\\b"), fmt(QColor(229, 192, 123))});
    m_rules.append({QRegularExpression("\\b(start|update|lateUpdate|onCollisionEnter|onCollisionExit|"
                                       "onTriggerEnter|onTriggerExit)\\b"),
                    fmt(QColor(97, 175, 239), true)});
    m_rules.append({QRegularExpression("\\b[0-9]+(\\.[0-9]+)?\\b"), fmt(QColor(209, 154, 102))});
    m_rules.append({QRegularExpression("\"[^\"]*\"|'[^']*'"), fmt(QColor(152, 195, 121))});
    m_comment = fmt(QColor(110, 118, 129));
}

void JsHighlighter::highlightBlock(const QString& text)
{
    for (const Rule& r : m_rules) {
        auto it = r.re.globalMatch(text);
        while (it.hasNext()) {
            auto m = it.next();
            setFormat(int(m.capturedStart()), int(m.capturedLength()), r.fmt);
        }
    }
    // 區塊註解 /* */ 與單行註解 //
    setCurrentBlockState(0);
    int start = previousBlockState() == 1 ? 0 : int(text.indexOf("/*"));
    while (start >= 0) {
        int end = int(text.indexOf("*/", start));
        int len;
        if (end < 0) {
            setCurrentBlockState(1);
            len = int(text.length()) - start;
        } else {
            len = end - start + 2;
        }
        setFormat(start, len, m_comment);
        start = int(text.indexOf("/*", start + len));
    }
    int sl = int(text.indexOf("//"));
    if (sl >= 0) {
        // 粗略避開字串裡的 //
        int quotes = int(text.left(sl).count('"') + text.left(sl).count('\''));
        if (quotes % 2 == 0)
            setFormat(sl, int(text.length()) - sl, m_comment);
    }
}

// ------------------------------------------------------------------ 行號欄
namespace {
class LineArea : public QWidget {
public:
    explicit LineArea(ScriptEditor* e) : QWidget(e), m_editor(e) {}
    QSize sizeHint() const override { return QSize(m_editor->lineNumberWidth(), 0); }

protected:
    void paintEvent(QPaintEvent* e) override { m_editor->paintLineNumbers(e); }

private:
    ScriptEditor* m_editor;
};
}

ScriptEditor::ScriptEditor(QWidget* parent) : QPlainTextEdit(parent)
{
    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    mono.setPointSize(13);
    setFont(mono);
    setTabStopDistance(QFontMetricsF(mono).horizontalAdvance(' ') * 4);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setStyleSheet("QPlainTextEdit{background:#282c34;color:#abb2bf;selection-background-color:#3e4451;}");
    new JsHighlighter(document());
    m_lines = new LineArea(this);
    connect(this, &QPlainTextEdit::blockCountChanged, this, [this] { setViewportMargins(lineNumberWidth(), 0, 0, 0); });
    connect(this, &QPlainTextEdit::updateRequest, this, [this](const QRect& r, int dy) {
        if (dy)
            m_lines->scroll(0, dy);
        else
            m_lines->update(0, r.y(), m_lines->width(), r.height());
    });
    setViewportMargins(lineNumberWidth(), 0, 0, 0);
}

int ScriptEditor::lineNumberWidth() const
{
    int digits = QString::number(std::max(1, blockCount())).size();
    return 16 + fontMetrics().horizontalAdvance('9') * std::max(3, digits);
}

void ScriptEditor::resizeEvent(QResizeEvent* e)
{
    QPlainTextEdit::resizeEvent(e);
    QRect cr = contentsRect();
    m_lines->setGeometry(QRect(cr.left(), cr.top(), lineNumberWidth(), cr.height()));
}

void ScriptEditor::paintLineNumbers(QPaintEvent* e)
{
    QPainter p(m_lines);
    p.fillRect(e->rect(), QColor(33, 37, 43));
    QTextBlock block = firstVisibleBlock();
    int number = block.blockNumber();
    int top = int(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + int(blockBoundingRect(block).height());
    p.setPen(QColor(99, 109, 131));
    while (block.isValid() && top <= e->rect().bottom()) {
        if (block.isVisible() && bottom >= e->rect().top())
            p.drawText(0, top, m_lines->width() - 8, fontMetrics().height(), Qt::AlignRight,
                       QString::number(number + 1));
        block = block.next();
        top = bottom;
        bottom = top + int(blockBoundingRect(block).height());
        ++number;
    }
}

void ScriptEditor::keyPressEvent(QKeyEvent* e)
{
    // Tab → 4 個空白；Enter → 保持縮排
    if (e->key() == Qt::Key_Tab && !(e->modifiers() & Qt::ShiftModifier)) {
        insertPlainText("    ");
        return;
    }
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        QString line = textCursor().block().text();
        QString indent;
        for (QChar c : line) {
            if (c == ' ' || c == '\t') indent += c;
            else break;
        }
        if (line.trimmed().endsWith('{'))
            indent += "    ";
        QPlainTextEdit::keyPressEvent(e);
        insertPlainText(indent);
        return;
    }
    QPlainTextEdit::keyPressEvent(e);
}

bool ScriptEditor::load(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    m_path = path;
    setPlainText(QString::fromUtf8(f.readAll()));
    document()->setModified(false);
    return true;
}

bool ScriptEditor::save()
{
    QFile f(m_path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.write(toPlainText().toUtf8());
    document()->setModified(false);
    return true;
}

void ScriptEditor::gotoLine(int line)
{
    QTextBlock block = document()->findBlockByNumber(std::max(0, line - 1));
    if (!block.isValid())
        return;
    QTextCursor c(block);
    c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    setTextCursor(c);
    centerCursor();
    setFocus();
    // 暫時把那一行標成紅色
    QTextEdit::ExtraSelection sel;
    sel.format.setBackground(QColor(120, 40, 40));
    sel.format.setProperty(QTextFormat::FullWidthSelection, true);
    sel.cursor = QTextCursor(block);
    setExtraSelections({sel});
}
