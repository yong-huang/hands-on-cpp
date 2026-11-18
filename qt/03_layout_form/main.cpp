// 03 · 表单 demo：填表 → 提交联动 → 双尺寸截图，全程程序化驱动
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QImage>
#include <QTimer>
#include "form_window.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    FormWindow w;
    w.setWindowTitle("form");
    w.resize(400, 300);
    w.show();

    QTimer::singleShot(800, [&] {
        w.nameEdit()->setText("李四");
        w.emailEdit()->setText("lisi@example.com");
        w.ageBox()->setValue(28);
        bool enabled = w.submitButton()->isEnabled();
        if (enabled) w.submitButton()->click();
        w.setWindowTitle(enabled ? "submitted" : "blocked");
        qDebug().noquote() << QString("fill+click: submit enabled=%1, title=%2")
                                  .arg(enabled).arg(w.windowTitle());
    });
    QTimer::singleShot(1400, [&] {
        w.resize(800, 600);
    });
    QTimer::singleShot(1900, [&] {
        QDir().mkpath("logs");
        QImage img = w.grab().toImage();
        bool ok = img.save("logs/layout_form.png");
        bool titleOk = w.windowTitle() == "submitted";
        qDebug().noquote() << QString("assert: title=%1, grab %2x%3 saved=%4")
                                  .arg(w.windowTitle()).arg(img.width())
                                  .arg(img.height()).arg(ok ? "true" : "false");
        app.exit((titleOk && ok) ? 0 : 1);
    });
    QTimer::singleShot(2400, [&] { app.exit(2); });
    return app.exec();
}
