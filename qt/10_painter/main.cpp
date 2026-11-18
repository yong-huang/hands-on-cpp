// 10 · 绘图板 demo：工具条（颜色/清空/撤销/保存）+ 程序化画对角线 + 截图
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QImage>
#include <QPushButton>
#include <QTest>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include "canvas.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QWidget w;
    w.setWindowTitle("painter");
    w.resize(460, 360);
    auto *canvas = new Canvas(&w);
    canvas->resize(440, 300);
    auto *undo = new QPushButton("撤销", &w);
    auto *clear = new QPushButton("清空", &w);
    auto *save = new QPushButton("保存", &w);
    auto *lay = new QVBoxLayout(&w);
    lay->addWidget(canvas);
    auto *tools = new QHBoxLayout();
    tools->addWidget(undo);
    tools->addWidget(clear);
    tools->addWidget(save);
    lay->addLayout(tools);
    QObject::connect(undo, &QPushButton::clicked, canvas, &Canvas::undo);
    QObject::connect(clear, &QPushButton::clicked, canvas, &Canvas::clear);
    QObject::connect(save, &QPushButton::clicked, canvas, [canvas] { canvas->saveToFile("logs/doodle.png"); });

    QTimer::singleShot(600, [&] {
        // 程序化画一条对角线（合成鼠标），再画一条竖线并撤销
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(60, 60));
        for (int i = 0; i <= 10; ++i)
            QTest::mouseMove(canvas, QPoint(60 + i * 10, 60 + i * 6));
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(160, 120));
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(300, 50));
        for (int i = 0; i <= 5; ++i) QTest::mouseMove(canvas, QPoint(300, 50 + i * 20));
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(300, 150));
        const QImage mid = canvas->grab().toImage();
        const bool stroke2Visible = mid.pixelColor(300, 90) == QColor(Qt::black);
        undo->click();
        const QImage after = canvas->grab().toImage();
        const bool stroke2Gone = after.pixelColor(300, 90) == QColor(Qt::white);
        const bool stroke1Kept = after.pixelColor(100, 84) == QColor(Qt::black);  // 对角线过 (100,84)
        qDebug().noquote() << QString("assert: stroke2 visible=%1 undoGone=%2 kept=%3")
                                  .arg(stroke2Visible).arg(stroke2Gone).arg(stroke1Kept);
        save->click();
    });
    QTimer::singleShot(1400, [&] {
        QDir().mkpath("logs");
        QImage img = w.grab().toImage();
        bool ok = img.save("logs/painter.png");
        qDebug().noquote() << QString("assert: grab %1x%2 saved=%3")
                                  .arg(img.width()).arg(img.height())
                                  .arg(ok ? "true" : "false");
        app.exit(ok ? 0 : 1);
    });
    QTimer::singleShot(1900, [&] { app.exit(2); });
    w.show();
    return app.exec();
}
