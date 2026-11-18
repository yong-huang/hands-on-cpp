// 05 · 对话框验收：查找双路径 / 颜色编程化 / 非模态不锁主窗口
#include <QSignalSpy>
#include <QTest>
#include "find_dialog.h"
#include "main_window.h"

class DialogsTest : public QObject {
    Q_OBJECT
private slots:
    // 验收①：自定义查找对话框——accept 路径父窗口拿到查找词；reject 路径 result==Rejected
    void find_dialog_two_paths() {
        MainWindow w;
        w.resize(420, 280);
        w.show();
        QTest::qWait(50);
        auto *dlg = w.findDialog();
        dlg->field()->setText("needle");
        dlg->okButton()->click();                    // 编程点击"查找"
        QCOMPARE(dlg->result(), static_cast<int>(QDialog::Accepted));
        QCOMPARE(w.lastQuery(), QString("needle"));  // 父窗口拿到查找词
        QCOMPARE(w.lastFound(), true);               // 且在正文中命中高亮
        QVERIFY(w.findDialog()->isHidden());         // accept 后对话框关闭

        dlg->show();
        QTest::qWait(30);
        dlg->cancelButton()->click();
        QCOMPARE(dlg->result(), static_cast<int>(QDialog::Rejected));
    }
    // 附带断言：findRequested 信号参数完整（文本 + 大小写开关）
    void signal_carries_both_args() {
        FindDialog dlg;
        QSignalSpy spy(&dlg, &FindDialog::findRequested);
        dlg.field()->setText("Needle");
        dlg.okButton()->click();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toString(), QString("Needle"));
        QCOMPARE(spy.at(0).at(1).toBool(), false);
    }
    // 验收②：QColorDialog 实例化 + setCurrentColor + accept —— 颜色断言零人工点击
    void color_dialog_programmatic() {
        MainWindow w;
        w.pickColorProgrammatically();
        QCOMPARE(w.lastColor(), QColor(0, 102, 204));
        // 反例注释：QColorDialog::getColor() 静态方法会 exec 阻塞等真人点击，
        // offscreen 下必然挂死 —— 标准对话框验收必须走实例化路径。
    }
    // 验收③：非模态 show() 后主窗口编程触发槽仍立即响应
    void modeless_keeps_parent_responsive() {
        MainWindow w;
        w.resize(420, 280);
        w.show();
        QTest::qWait(50);
        w.findDialog()->show();          // 非模态打开
        QTest::qWait(30);
        QVERIFY(w.findDialog()->isVisible());
        w.probeUi();                     // 编程触发主窗口探针槽
        QVERIFY(w.lastFound());          // 槽已执行：主窗口未被对话框锁住
        QVERIFY(w.findDialog()->isVisible());
    }
};

QTEST_MAIN(DialogsTest)
#include "test_dialogs.moc"
