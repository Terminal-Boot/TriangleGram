import argparse
from pathlib import Path
import tempfile
from native_qt import build_and_run


parser = argparse.ArgumentParser()
parser.add_argument('--qmake', type=Path, required=True)
parser.add_argument('--jom', type=Path, required=True)
parser.add_argument('--scratch', type=Path, required=True)
args = parser.parse_args()
source = Path(__file__).resolve().parents[2] / 'SourceFiles'
text = (source / 'history/history_widget.cpp').read_text(encoding='utf-8')
body = text.split('void HistoryWidget::fieldChanged() {', 1)[1].split('if (_stashHintManager)', 1)[0]
body = body.replace('u"= "_q', 'QStringLiteral("= ")')
args.scratch.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(prefix='calculator-field-', dir=args.scratch) as scratch:
    root = Path(scratch)
    prefix = r'''
#include "trianglegram/features/inline_calculator.h"
#include <QtWidgets/QApplication>
#include <QtWidgets/QTextEdit>
#include <QtGui/QTextCursor>
#include <QtGui/QKeyEvent>
#include <QtCore/QEvent>
#include <cstdlib>
#include <cstdio>
#include <crtdbg.h>
template <typename Callback> void InvokeQueued(QObject *context, Callback callback) {
    QMetaObject::invokeMethod(context, callback, Qt::QueuedConnection);
}
void CheckAt(bool value, int line) {
    if (!value) { fprintf(stderr, "Qt field assertion failed at line %d\n", line); std::abort(); }
}
#define Check(value) CheckAt(value, __LINE__)
struct Field : QTextEdit { QString getLastText() const { return toPlainText(); } };
struct HistoryWidget {
    Field *_field;
    enum TextUpdateEvent { SendTyping = 1 };
    int _textUpdateEvents = SendTyping;
    void fieldChanged();
};
void HistoryWidget::fieldChanged() {
'''
    suffix = r'''
}
void Pump() {
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    QCoreApplication::processEvents();
}
int main(int argc, char *argv[]) {
    _set_error_mode(_OUT_TO_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    QApplication application(argc, argv);
    Field field;
    HistoryWidget history{ &field };
    QObject::connect(&field, &QTextEdit::textChanged, [&] { history.fieldChanged(); });
    for (const auto character : QStringLiteral("125*8= ")) {
        auto key = QKeyEvent(QEvent::KeyPress, character.unicode(), Qt::NoModifier, QString(character));
        QApplication::sendEvent(&field, &key);
    }
    Pump();
    Check(field.toPlainText() == "125*8=1000 ");
    field.undo();
    Pump();
    Check(field.toPlainText() != "125*8=1000 ");
    Check(field.toPlainText() == "125*8= ");
    field.redo();
    Pump();
    Check(field.toPlainText() == "125*8=1000 ");
    field.clear();
    field.insertPlainText("hello 2+2= ");
    Pump();
    Check(field.toPlainText() == "hello 2+2= ");
    field.clear();
    field.insertPlainText("1/0= ");
    Pump();
    Check(field.toPlainText() == "1/0= ");
    field.clear();
    field.setFontWeight(QFont::Bold);
    field.insertPlainText("2+3= ");
    Pump();
    Check(field.toPlainText() == "2+3=5 ");
    auto cursor = field.textCursor();
    cursor.setPosition(5);
    cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
    Check(cursor.charFormat().fontWeight() == QFont::Bold);
    field.clear();
    field.insertPlainText("2+2= ");
    field.insertPlainText("changed");
    Pump();
    Check(field.toPlainText() == "2+2= changed");
    history._textUpdateEvents = 0;
    field.setPlainText("3*3= ");
    Pump();
    Check(field.toPlainText() == "3*3= ");
    puts("PASS real Qt field completion, formatting, undo/redo, stale edit and draft restoration");
}
'''
    (root / 'test.cpp').write_text(prefix + body + suffix, encoding='utf-8')
    build_and_run(root, args.qmake, args.jom, modules=['widgets'], includes=[source], timeout=20)
