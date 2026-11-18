// 01 · 构建体系与第一个窗口
// 一个最小 Qt Widgets 程序：窗口 + 按钮 + 事件循环 + 离屏截图。
// offscreen 模式下按钮点击由 QTimer 程序化触发，全程无人交互，
// 退出码 0 = 标题断言通过 + 截图落盘成功。
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QImage>
#include <QPushButton>
#include <QTimer>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    QWidget w;
    w.setWindowTitle("first_window");
    w.resize(480, 320);

    auto *btn = new QPushButton("点击改标题", &w);
    btn->setGeometry(160, 130, 160, 60);  // 居中手工放一个按钮：布局系统是项目 3 的主题

    int clicks = 0;
    QObject::connect(btn, &QPushButton::clicked, [&] {
        ++clicks;
        w.setWindowTitle(QString("clicked %1 times").arg(clicks));
    });

    // 500ms：程序化点击（与真实鼠标走同一条信号派发路径）
    QTimer::singleShot(500, [&] { btn->click(); });

    // 1200ms：验收断言——标题确实被点击改写 + grab 截图落盘
    QTimer::singleShot(1200, [&] {
        QDir().mkpath("logs");
        QImage img = w.grab().toImage();  // 把窗口当前像素读成 QImage，离屏模式同样有效
        bool saved = img.save("logs/first_window.png");
        bool titleOk = w.windowTitle() == QString("clicked 1 times");
        qDebug().noquote() << QString("assert title: '%1' -> %2")
                                  .arg(w.windowTitle())
                                  .arg(titleOk ? "PASS" : "FAIL");
        qDebug().noquote() << QString("assert grab: %1x%2 saved=%3")
                                  .arg(img.width())
                                  .arg(img.height())
                                  .arg(saved ? "true" : "false");
        app.exit((titleOk && saved && img.width() > 0) ? 0 : 1);
    });

    // 2000ms：兜底退出（断言定时器因异常未触发时不至于挂死）
    QTimer::singleShot(2000, [&] { app.exit(2); });

    w.show();
    return app.exec();  // 事件循环：阻塞取事件、派发信号，直到有人调 quit/exit
}
