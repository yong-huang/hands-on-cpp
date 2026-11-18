// 03 · 联系人表单验收测试：validator 两态 / 按钮联动 / 布局自适应不越界
#include <QTest>
#include "form_window.h"

class FormTest : public QObject {
    Q_OBJECT
private slots:
    // 验收①：validator 三态——不可能合法 Invalid / 可补全 Intermediate / 合法 Acceptable
    // （实测教学点："abc" 不是 Invalid 而是 Intermediate，它还能补全成合法邮箱）
    void validator_three_states() {
        FormWindow w;
        auto *v = w.emailEdit()->validator();
        QString never = "a@b c";   // 空格不在字符集里，补再多字符也无法合法
        int pos = never.size();
        QCOMPARE(v->validate(never, pos), QValidator::Invalid);
        QString partial = "abc";   // 还没有 @，但继续输入可以合法
        pos = partial.size();
        QCOMPARE(v->validate(partial, pos), QValidator::Intermediate);
        QString good = "a@b.co";
        pos = good.size();
        QCOMPARE(v->validate(good, pos), QValidator::Acceptable);
    }
    // 验收②：必填项任一为空 → 提交禁用；填齐 → 启用（信号驱动联动）
    void required_fields_drive_submit() {
        FormWindow w;
        QVERIFY(!w.submitButton()->isEnabled());   // 初始全空
        w.nameEdit()->setText("张三");
        w.emailEdit()->setText("z@x.io");
        QVERIFY(w.submitButton()->isEnabled());    // 填齐
        w.emailEdit()->setText("");
        QVERIFY(!w.submitButton()->isEnabled());   // 清空邮箱又禁用
    }
    // 附带断言：spin 与 slider 双向镜像
    void spin_slider_mirror() {
        FormWindow w;
        w.ageBox()->setValue(30);
        QCOMPARE(w.ageSlider()->value(), 30);
        w.ageSlider()->setValue(50);
        QCOMPARE(w.ageBox()->value(), 50);
    }
    // 验收③：两种窗口尺寸下，直接子控件 geometry 全部落在窗口 rect 内（布局自适应）
    void resize_keeps_children_inside() {
        FormWindow w;
        for (int height : {300, 600}) {
            w.resize(400, height);
            w.show();
            QTest::qWait(60);  // 让布局事件派发完成
            const QRect wr = w.rect();
            const auto kids = w.findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly);
            for (QWidget *k : kids) {
                if (!k->isVisible()) continue;
                QVERIFY2(wr.contains(k->geometry()),
                         qPrintable(QString("%1 越界: %2 不在 %3")
                                        .arg(k->metaObject()->className())
                                        .arg("child rect")
                                        .arg("window rect")));
            }
        }
    }
};

QTEST_MAIN(FormTest)
#include "test_form.moc"
