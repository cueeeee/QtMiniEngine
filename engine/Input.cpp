#include "Input.h"
#include <QKeyEvent>
#include <QKeySequence>

QSet<QString> Input::s_held, Input::s_down, Input::s_up;
QSet<int> Input::s_mouseHeld, Input::s_mouseDown, Input::s_mouseUp;
QPointF Input::mouseWorld;
QPointF Input::mouseScreen;

QString Input::keyName(int k)
{
    if (k >= Qt::Key_A && k <= Qt::Key_Z)
        return QString(QChar('a' + (k - Qt::Key_A)));
    if (k >= Qt::Key_0 && k <= Qt::Key_9)
        return QString(QChar('0' + (k - Qt::Key_0)));
    switch (k) {
    case Qt::Key_Left: return "left";
    case Qt::Key_Right: return "right";
    case Qt::Key_Up: return "up";
    case Qt::Key_Down: return "down";
    case Qt::Key_Space: return "space";
    case Qt::Key_Return:
    case Qt::Key_Enter: return "enter";
    case Qt::Key_Escape: return "escape";
    case Qt::Key_Shift: return "shift";
    case Qt::Key_Control: return "ctrl";
    case Qt::Key_Alt: return "alt";
    case Qt::Key_Meta: return "meta";
    case Qt::Key_Tab: return "tab";
    case Qt::Key_Backspace: return "backspace";
    default: return QKeySequence(k).toString(QKeySequence::PortableText).toLower();
    }
}

QString Input::normalize(const QString& name)
{
    QString n = name.trimmed().toLower();
    if (n == "arrowleft") return "left";
    if (n == "arrowright") return "right";
    if (n == "arrowup") return "up";
    if (n == "arrowdown") return "down";
    if (n == "return") return "enter";
    if (n == "esc") return "escape";
    if (n == " " || n == "spacebar") return "space";
    if (n == "control") return "ctrl";
    return n;
}

void Input::keyPressed(QKeyEvent* e)
{
    if (e->isAutoRepeat())
        return;
    QString n = keyName(e->key());
    if (!s_held.contains(n))
        s_down.insert(n);
    s_held.insert(n);
}

void Input::keyReleased(QKeyEvent* e)
{
    if (e->isAutoRepeat())
        return;
    QString n = keyName(e->key());
    s_held.remove(n);
    s_up.insert(n);
}

void Input::mousePressed(int b)
{
    if (!s_mouseHeld.contains(b))
        s_mouseDown.insert(b);
    s_mouseHeld.insert(b);
}

void Input::mouseReleased(int b)
{
    s_mouseHeld.remove(b);
    s_mouseUp.insert(b);
}

void Input::endFrame()
{
    s_down.clear();
    s_up.clear();
    s_mouseDown.clear();
    s_mouseUp.clear();
}

void Input::reset()
{
    s_held.clear();
    s_mouseHeld.clear();
    endFrame();
}

bool Input::key(const QString& n) { return s_held.contains(normalize(n)); }
bool Input::keyDown(const QString& n) { return s_down.contains(normalize(n)); }
bool Input::keyUp(const QString& n) { return s_up.contains(normalize(n)); }
bool Input::mouse(int b) { return s_mouseHeld.contains(b); }
bool Input::mouseDown(int b) { return s_mouseDown.contains(b); }
bool Input::mouseUp(int b) { return s_mouseUp.contains(b); }
