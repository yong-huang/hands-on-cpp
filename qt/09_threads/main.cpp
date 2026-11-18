// 09 · 批量图片 demo：启动并发 → 进度条走满 → 完成 → 截图，全程程序化
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QImage>
#include <QTimer>
#include "batch_window.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    BatchWindow w;
    w.setWindowTitle("batch_images");
    w.resize(420, 360);
    w.show();

    QTimer::singleShot(500, [&] { w.startBatch(200); });
    QTimer::singleShot(1600, [&] {
        const QVector<QThread *> th = w.recorder().threads();
        const QThread *mainT = QThread::currentThread();
        bool offMain = true;
        for (QThread *t : th) if (t == mainT) offMain = false;
        qDebug().noquote() << QString("assert: processed=%1 offMain=%2 allDone=%3")
                                  .arg(th.size()).arg(offMain).arg(w.allDone());
        w.setWindowTitle(w.allDone() ? "done" : "incomplete");
    });
    QTimer::singleShot(1900, [&] {
        QDir().mkpath("logs");
        QImage img = w.grab().toImage();
        bool ok = img.save("logs/threads.png");
        qDebug().noquote() << QString("assert: grab %1x%2 saved=%3")
                                  .arg(img.width()).arg(img.height())
                                  .arg(ok ? "true" : "false");
        app.exit((ok && w.allDone()) ? 0 : 1);
    });
    QTimer::singleShot(2600, [&] { app.exit(2); });
    return app.exec();
}
