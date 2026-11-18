// 05 · 对话框 demo：非模态查找对话框 → 编程查找命中 → 截图，全程无人交互
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QImage>
#include <QPushButton>
#include <QTimer>
#include "main_window.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    MainWindow w;
    w.setWindowTitle("dialogs");
    w.resize(420, 280);
    w.show();

    QTimer::singleShot(600, [&] {
        auto *dlg = w.findDialog();
        dlg->show();                        // 非模态：主窗口仍可交互
        dlg->field()->setText("needle");
        dlg->okButton()->click();           // 编程点击"查找"
        qDebug().noquote() << QString("after find: query='%1' found=%2, dialog hidden=%3")
                                  .arg(w.lastQuery()).arg(w.lastFound())
                                  .arg(dlg->isHidden() ? "true" : "false");
        w.pickColorProgrammatically();      // 颜色对话框实例化路径
        qDebug().noquote() << QString("picked color: %1").arg(w.lastColor().name());
    });
    QTimer::singleShot(1400, [&] {
        QDir().mkpath("logs");
        QImage img = w.grab().toImage();
        bool ok = img.save("logs/dialogs.png");
        bool good = w.lastFound() && w.lastColor() == QColor(0, 102, 204);
        qDebug().noquote() << QString("assert: found=%1 color=%2, grab %3x%4 saved=%5")
                                  .arg(w.lastFound())
                                  .arg(w.lastColor() == QColor(0, 102, 204))
                                  .arg(img.width()).arg(img.height())
                                  .arg(ok ? "true" : "false");
        app.exit((good && ok) ? 0 : 1);
    });
    QTimer::singleShot(1900, [&] { app.exit(2); });
    return app.exec();
}
