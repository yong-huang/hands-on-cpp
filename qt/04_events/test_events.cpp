// 04 · 事件系统验收测试：日志顺序 / Tab 拦截 / 脏数据关闭拦截
#include <QTest>
#include "editor_window.h"

class EventsTest : public QObject {
    Q_OBJECT
private slots:
    // 验收①：合成鼠标键盘事件 → 事件日志按预期顺序记录
    void synthetic_events_are_logged_in_order() {
        EditorWindow w;
        w.resize(400, 300);
        w.show();
        QTest::qWait(50);
        auto *edit = w.edit();
        edit->setFocus();
        QTest::keyClicks(edit, "hi");                 // 两次 KeyPress（H、I）
        QTest::mouseClick(edit, Qt::LeftButton);      // 一次 MousePress
        QTest::keyClick(edit, Qt::Key_S, Qt::ControlModifier);  // QShortcut 触发
        const auto &log = w.eventLog();
        QVERIFY(log.contains(QString("KeyPress:%1").arg(int(Qt::Key_H))));
        QVERIFY(log.contains(QString("KeyPress:%1").arg(int(Qt::Key_I))));
        QVERIFY(log.contains("MousePress"));
        QVERIFY(log.contains("Shortcut:Ctrl+S"));
        // 顺序断言：键入在最前，鼠标其次，快捷键最后
        const int lastKey = log.lastIndexOf(QString("KeyPress:%1").arg(int(Qt::Key_I)));
        const int mouseIdx = log.indexOf("MousePress");
        const int shortcutIdx = log.indexOf("Shortcut:Ctrl+S");
        QVERIFY(lastKey < mouseIdx && mouseIdx < shortcutIdx);
    }
    // 验收②：eventFilter 拦截 Tab 改写行为——插入四空格且焦点不被移交
    void filter_intercepts_tab() {
        EditorWindow w;
        w.resize(400, 300);
        w.show();
        QTest::qWait(50);
        auto *edit = w.edit();
        edit->setFocus();
        QTest::keyClick(edit, Qt::Key_Tab);
        QCOMPARE(edit->toPlainText(), QString("    "));       // 四空格而非 \t 或焦点跳走
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(edit));  // 焦点仍在编辑框
        QVERIFY(w.eventLog().contains(QString("KeyPress:%1").arg(int(Qt::Key_Tab))));
    }
    // 验收③：脏数据时 close() 被 closeEvent 拦截；确认放行后正常关闭
    void dirty_close_is_intercepted() {
        EditorWindow w;
        w.resize(400, 300);
        w.show();
        QTest::qWait(50);
        w.edit()->setPlainText("unsaved changes");
        QVERIFY(w.isDirty());
        int asked = 0;
        w.setConfirmHook([&] { ++asked; return false; });  // 用户选择"取消"
        w.close();
        QVERIFY(w.isVisible());          // 拦截生效：窗口仍在
        QCOMPARE(asked, 1);              // 确认被询问过一次
        w.setConfirmHook([] { return true; });  // 选择"丢弃并关闭"
        w.close();
        QVERIFY(!w.isVisible());
    }
};

QTEST_MAIN(EventsTest)
#include "test_events.moc"
