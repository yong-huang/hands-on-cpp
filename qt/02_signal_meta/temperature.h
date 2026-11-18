#pragma once
// TemperatureConverter —— 自定义 QObject 子类：Q_OBJECT / Q_PROPERTY / 自定义信号
// moc（元对象编译器）扫描这个头文件，为信号槽生成元信息表，
// 没有这份元信息，按字符串名调用（invokeMethod）与属性系统都不存在。
#include <QObject>
#include <QtGlobal>

class TemperatureConverter : public QObject {
    Q_OBJECT
    // 属性系统入口：READ/WRITE/NOTIFY 三件套让 Qt 元对象知道 celsius 是什么
    Q_PROPERTY(double celsius READ celsius WRITE setCelsius NOTIFY celsiusChanged)

public:
    explicit TemperatureConverter(QObject *parent = nullptr) : QObject(parent) {}
    double celsius() const { return m_celsius; }

public slots:
    // 槽：外部既可用函数指针连接，也可用 invokeMethod 按字符串名调用
    void setCelsius(double c) {
        if (qFuzzyCompare(m_celsius, c)) return;  // 同值重复设置不重复广播
        m_celsius = c;
        emit converted(c * 9.0 / 5.0 + 32.0);     // 自定义信号：换算结果对外广播
        emit celsiusChanged(c);                   // Q_PROPERTY 的 NOTIFY 约定
    }
    // 带返回值的槽：invokeMethod + Q_RETURN_ARG 的演示对象
    double celsiusToFahrenheit(double c) { return c * 9.0 / 5.0 + 32.0; }

signals:
    void converted(double fahrenheit);
    void celsiusChanged(double celsius);

private:
    double m_celsius = 0.0;
};
