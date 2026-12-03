#pragma once
// ScriptEditor —— 內建 JavaScript 編輯器（行號 + 語法上色）
#include <QPlainTextEdit>
#include <QSyntaxHighlighter>
#include <QRegularExpression>

class JsHighlighter : public QSyntaxHighlighter {
public:
    explicit JsHighlighter(QTextDocument* doc);

protected:
    void highlightBlock(const QString& text) override;

private:
    struct Rule {
        QRegularExpression re;
        QTextCharFormat fmt;
    };
    QList<Rule> m_rules;
    QTextCharFormat m_comment;
};

class ScriptEditor : public QPlainTextEdit {
    Q_OBJECT
public:
    explicit ScriptEditor(QWidget* parent = nullptr);
    bool load(const QString& path);
    bool save();
    void gotoLine(int line);
    QString path() const { return m_path; }
    int lineNumberWidth() const;
    void paintLineNumbers(QPaintEvent* e);

protected:
    void resizeEvent(QResizeEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;

private:
    QWidget* m_lines;
    QString m_path;
};
