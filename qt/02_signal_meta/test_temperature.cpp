// 02 · 温度换算器验收测试：QSignalSpy / invokeMethod / disconnect 三条断言
#include <QSignalSpy>
#include <QTest>
#include "temperature.h"

// 成员函数槽接收者（connect 四种写法之三）：断开前后用它计数
class Counter : public QObject {
    Q_OBJECT
public:
    int n = 0;
public slots:
    void bump(double) { ++n; }
};

class TemperatureTest : public QObject {
    Q_OBJECT
private slots:
    // 验收①：QSignalSpy 捕获自定义信号，参数值与次数都可断言
    // ⚠️ Qt 6.12 起 QSignalSpy 只继承 QList<QList<QVariant>>，不再是 QObject 子类——
    //    它只能"捕获记录"，不能作为接收者参与 connect/disconnect（本机实测教训）
    void spy_captures_converted() {
        TemperatureConverter t;
        QSignalSpy spy(&t, &TemperatureConverter::converted);
        t.setCelsius(25.0);
        QCOMPARE(spy.count(), 1);
        QVERIFY(qFuzzyCompare(spy.at(0).at(0).toDouble(), 77.0));
        QCOMPARE(t.property("celsius").toDouble(), 25.0);  // Q_PROPERTY 读路径
    }
    // 验收②：按字符串名调用——元信息存在性的直接证据
    void invoke_by_name() {
        TemperatureConverter t;
        double f = 0;
        bool ok = QMetaObject::invokeMethod(&t, "celsiusToFahrenheit",
                    Qt::DirectConnection, Q_RETURN_ARG(double, f), Q_ARG(double, 100.0));
        QVERIFY(ok);
        QVERIFY(qFuzzyCompare(f, 212.0));
        QSignalSpy spy(&t, &TemperatureConverter::converted);
        ok = QMetaObject::invokeMethod(&t, "setCelsius", Q_ARG(double, 25.0));
        QVERIFY(ok);
        QCOMPARE(spy.count(), 1);  // 按名调用的槽同样走信号广播
    }
    // 验收③：disconnect 之后信号不再投递，接收者计数保持不变
    // 断开与连接用同一对函数指针（发送者信号 × 接收者槽），编译期即检查签名匹配
    void disconnect_stops_delivery() {
        TemperatureConverter t;
        Counter c;
        QObject::connect(&t, &TemperatureConverter::converted, &c, &Counter::bump);
        t.setCelsius(20.0);
        QCOMPARE(c.n, 1);
        bool ok = QObject::disconnect(&t, &TemperatureConverter::converted,
                                      &c, &Counter::bump);
        QVERIFY(ok);
        t.setCelsius(50.0);
        QCOMPARE(c.n, 1);  // 断开后不再增长
    }
};

QTEST_MAIN(TemperatureTest)
#include "test_temperature.moc"
