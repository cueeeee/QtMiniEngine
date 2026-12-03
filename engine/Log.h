#pragma once
// Log —— 全域訊息（編輯器 Console 面板會接這個 signal）
#include <QObject>
#include <QString>

class Log : public QObject {
    Q_OBJECT
public:
    enum Level { Info, Warning, Error };
    static Log* instance();
    static void info(const QString& msg);
    static void warn(const QString& msg);
    static void error(const QString& msg);

signals:
    void message(int level, const QString& text);

private:
    void emitMessage(int level, const QString& text);
};
