// 04 · 编辑器雏形 demo：键入 → Tab 拦截 → 点击 → Ctrl+S → 截图，全程程序化
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QImage>
#include <QTimer>
#include <QTest>
#include "editor_window.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    EditorWindow w;
    w.setWindowTitle("editor_rough");
    w.resize(420, 280);
    w.show();

    QTimer::singleShot(600, [&] {
        auto *edit = w.edit();
        edit->setFocus();
        QTest::keyClicks(edit, "hello");                        // 键入
        QTest::keyClick(edit, Qt::Key_Tab);                     // 过滤器改插四空格
        QTest::mouseClick(edit, Qt::LeftButton);                // 鼠标点击
        QTest::keyClick(edit, Qt::Key_S, Qt::ControlModifier);  // 快捷键保存（清脏标记）
        const auto &log = w.eventLog();
        bool tabOk = edit->toPlainText().contains("    ");
        bool savedOk = !w.isDirty();
        qDebug().noquote() << QString("assert: tab4spaces=%1, saved=%2, events=%3")
                                  .arg(tabOk).arg(savedOk).arg(log.size());
        for (const QString &s : log) qDebug().noquote() << "  log:" << s;
    });
    QTimer::singleShot(1400, [&] {
        QDir().mkpath("logs");
        QImage img = w.grab().toImage();
        bool ok = img.save("logs/events.png");
        qDebug().noquote() << QString("assert: grab %1x%2 saved=%3")
                                  .arg(img.width()).arg(img.height())
                                  .arg(ok ? "true" : "false");
        app.exit(ok ? 0 : 1);
    });
    QTimer::singleShot(1900, [&] { app.exit(2); });
    return app.exec();
}
