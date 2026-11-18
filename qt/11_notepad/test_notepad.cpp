// 11 · 记事本验收：场景脚本全程断言 / 未保存关闭三选一 / 设置与最近文件
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include "notepad.h"

class NotepadTest : public QObject {
    Q_OBJECT
private slots:
    // 验收①：程序化场景——输入→脏→saveAs→重开内容一致，全程自动断言
    void full_flow_roundtrip() {
        QTemporaryDir dir;
        Notepad n(dir.filePath("n1.ini"));
        n.resize(520, 380);
        n.show();
        QTest::qWait(50);
        QTest::keyClicks(n.findChild<QTextEdit *>(), "Hello Notepad Pro");
        // ⚠️ keyClicks 只支持 ASCII（qasciikey 对中文/换行直接断言）；中文内容走 setPlainText
        auto *ed = n.findChild<QTextEdit *>();
        ed->setPlainText("Hello Notepad Pro\n中文内容 ✓");
        ed->document()->setModified(true);   // setPlainText 会重置脏标志，程序化注入要显式置脏
        QVERIFY(n.isDirty());                                  // 脏标志出现
        QVERIFY(n.windowTitle().startsWith("● "));             // 标题带未保存点

        const QString path = dir.filePath("note.txt");
        n.setAskSavePath([path](QString) { return path; });
        QVERIFY(n.saveAsFile());                               // 另存为成功
        QVERIFY(!n.isDirty());                                 // 保存后清脏
        QVERIFY(n.windowTitle().startsWith("note.txt"));

        Notepad n2(dir.filePath("n1.ini"));                    // "重开"：新窗口读同一文件
        n2.openFile(path);
        QCOMPARE(n2.findChild<QTextEdit *>()->toPlainText(),
                 QString("Hello Notepad Pro\n中文内容 ✓"));     // 内容一致（含中文）
        QCOMPARE(n2.windowTitle(), QString("note.txt - Notepad Pro"));
    }
    // 验收②：未保存 close() 被拦截 → 选择保存后正常关闭
    void dirty_close_three_choices() {
        QTemporaryDir dir;
        Notepad n(dir.filePath("n2.ini"));
        n.resize(520, 380);
        n.show();
        QTest::qWait(50);
        QTest::keyClicks(n.findChild<QTextEdit *>(), "unsaved");
        QVERIFY(n.isDirty());

        n.setCloseChoice([] { return Notepad::CloseChoice::Cancel; });
        n.close();
        QVERIFY(n.isVisible());                                // 取消：窗口仍在

        const QString path = dir.filePath("saved.txt");
        n.setAskSavePath([path](QString) { return path; });
        n.setCloseChoice([] { return Notepad::CloseChoice::Save; });
        n.close();                                             // 选保存 → 写盘后放行
        QVERIFY(!n.isVisible());
        QVERIFY(QFile::exists(path));                          // 保存确实发生
    }
    // 验收③：最近文件 ≤5 去重置顶 + 重启恢复窗口几何
    void settings_and_recent_restored() {
        QTemporaryDir dir;
        const QString ini = dir.filePath("n3.ini");
        const QRect geo(120, 90, 700, 500);
        {
            Notepad n(ini);
            n.resize(700, 500);
            n.move(120, 90);
            QTest::qWait(30);
            n.close();                                         // closeEvent 存几何
            for (int i = 0; i < 7; ++i) {                      // 7 个文件：上限 5
                QFile f(dir.filePath(QString("f%1.txt").arg(i)));
                f.open(QIODevice::WriteOnly);
                f.write("x");
                f.close();
                n.openFile(dir.filePath(QString("f%1.txt").arg(i)));
            }
        }
        {
            QSettings s(ini, QSettings::IniFormat);
            QCOMPARE(s.value("window/geometry").toRect(), geo);  // 几何恢复数据在
            RecentFiles r(&s);
            const QStringList list = r.list();
            QCOMPARE(list.size(), 5);                            // 只留 5 条
            QCOMPARE(list.front(), dir.filePath("f6.txt"));      // 最新在前
            QCOMPARE(list.back(), dir.filePath("f2.txt"));       // 最旧的 f0/f1 被挤掉
            QVERIFY(!list.contains(dir.filePath("f0.txt")));
        }
        {
            Notepad n(ini);                                      // 重启：几何恢复
            n.show();
            QTest::qWait(30);
            QCOMPARE(n.geometry(), geo);
            QCOMPARE(n.recentMenu()->actions().size(), 5);       // 菜单 5 条
        }
    }
};

QTEST_MAIN(NotepadTest)
#include "test_notepad.moc"
