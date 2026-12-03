#include "Log.h"
#include <cstdio>

Log* Log::instance()
{
    static Log* log = new Log;
    return log;
}

void Log::emitMessage(int level, const QString& text)
{
    static const char* prefix[] = {"[info] ", "[warn] ", "[error] "};
    std::fprintf(stderr, "%s%s\n", prefix[level], text.toUtf8().constData());
    emit message(level, text);
}

void Log::info(const QString& msg) { instance()->emitMessage(Info, msg); }
void Log::warn(const QString& msg) { instance()->emitMessage(Warning, msg); }
void Log::error(const QString& msg) { instance()->emitMessage(Error, msg); }
