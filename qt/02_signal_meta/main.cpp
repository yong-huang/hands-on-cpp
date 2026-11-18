// 02 · 温度换算器 demo：函数指针与 lambda 两种 connect 同台演示
// offscreen 下程序化输入并点击，截图后退出，全程无人工交互。
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include "temperature.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    TemperatureConverter conv;

    QWidget w;
    w.setWindowTitle("temperature_converter");
    w.resize(360, 160);
    auto *edit = new QLineEdit(&w);
    auto *btn = new QPushButton("转换为华氏", &w);
    auto *label = new QLabel("-", &w);
    auto *lay = new QVBoxLayout(&w);
    lay->addWidget(edit);
    lay->addWidget(btn);
    lay->addWidget(label);

    // connect 写法一：成员函数指针（编译期检查签名）
    QObject::connect(&conv, &TemperatureConverter::converted, &w,
                     [label](double f) { label->setText(QString::number(f) + " °F"); });
    // connect 写法二：lambda 接输入框读数再驱动槽（编译器同样静态检查）
    QObject::connect(btn, &QPushButton::clicked, &w, [&] {
        conv.setCelsius(edit->text().toDouble());
    });

    // offscreen 演示脚本：800ms 程序化输入并点击 → 1400ms 截图断言 → 1800ms 兜底退出
    QTimer::singleShot(800, [&] {
        edit->setText("25");
        btn->click();
        qDebug().noquote() << QString("after click, label = '%1'").arg(label->text());
    });
    QTimer::singleShot(1400, [&] {
        QDir().mkpath("logs");
        QImage img = w.grab().toImage();
        bool ok = img.save("logs/signal_meta.png");
        bool labelOk = label->text().endsWith("°F");
        qDebug().noquote() << QString("assert: label ends °F=%1, grab %2x%3 saved=%4")
                                  .arg(labelOk).arg(img.width()).arg(img.height())
                                  .arg(ok ? "true" : "false");
        app.exit((labelOk && ok) ? 0 : 1);
    });
    QTimer::singleShot(1800, [&] { app.exit(2); });

    w.show();
    return app.exec();
}
