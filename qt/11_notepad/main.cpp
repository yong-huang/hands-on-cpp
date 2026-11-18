// 11 · 记事本 demo：新建→输入→另存→查找→二次置脏→关闭拦截→保存退出→截图
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>
#include <QTextEdit>
#include <QTimer>
#include "notepad.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);  // 场景要演示"关窗"，先禁止自动退出
    QDir().mkpath("logs");
    QTemporaryDir dir;
    Notepad n("logs/notepad.ini");
    n.resize(560, 400);
    n.show();

    QTimer::singleShot(600, [&] {
        const QString path = dir.filePath("demo.txt");
        n.setAskSavePath([path](QString) { return path; });
        n.setCloseChoice([] { return Notepad::CloseChoice::Save; });  // 关闭时选保存
        auto *ed = n.findChild<QTextEdit *>();
        QTest::keyClicks(ed, "Notepad Pro demo");          // ASCII 键入 → 置脏
        qDebug().noquote() << QString("dirty=%1 title='%2'").arg(n.isDirty()).arg(n.windowTitle());

        n.findDialog()->show();                            // 非模态查找
        n.findDialog()->field()->setText("demo");
        n.findDialog()->okButton()->click();               // 编程查找命中
        n.findDialog()->close();
        n.saveAsFile();                                    // 另存（钩子给固定路径）
        qDebug().noquote() << QString("saved=%1 dirty=%2 title='%3'")
                                  .arg(QFile::exists(path)).arg(n.isDirty()).arg(n.windowTitle());

        QTest::keyClicks(ed, " more");                     // 二次置脏
        n.close();                                         // 关闭拦截 → 注入的"保存"生效
        qDebug().noquote() << QString("after close: hidden=%1 recentCount=%2")
                                  .arg(!n.isVisible())
                                  .arg(n.recentMenu()->actions().size());
    });
    QTimer::singleShot(1500, [&] {
        QImage img = n.grab().toImage();
        bool ok = img.save("logs/notepad.png");
        bool good = QFile::exists(dir.filePath("demo.txt")) && !n.isVisible();
        qDebug().noquote() << QString("assert: grab %1x%2 saved=%3 good=%4")
                                  .arg(img.width()).arg(img.height())
                                  .arg(ok ? "true" : "false").arg(good);
        app.exit((ok && good) ? 0 : 1);
    });
    QTimer::singleShot(2000, [&] { app.exit(2); });
    return app.exec();
}
