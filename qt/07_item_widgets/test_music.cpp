// 07 · 音乐库验收：填充与过滤 / action 编程触发 / 树层级展开
#include <QSignalSpy>
#include <QTest>
#include "music_library.h"

class MusicTest : public QObject {
    Q_OBJECT
private slots:
    // 验收①：程序化填充 50 首 → rowCount 断言；过滤关键词 → 可见行数断言
    void seed_and_filter() {
        MusicLibrary w;
        w.resize(640, 400);
        w.show();
        QTest::qWait(50);
        w.seedLibrary();
        QCOMPARE(w.table()->rowCount(), 50);

        QSignalSpy spy(&w, &MusicLibrary::filterChanged);
        w.searchBox()->setText("Track 3");           // 每专辑 1 首 × 10 专辑
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toInt(), 10);       // 可见行数
        int shown = 0;
        for (int r = 0; r < w.table()->rowCount(); ++r)
            if (!w.table()->isRowHidden(r)) ++shown;
        QCOMPARE(shown, 10);                         // 双口径互证
    }
    // 验收②：右键菜单 action（标记喜欢）编程触发 → 对应行状态变化
    void like_action_changes_row() {
        MusicLibrary w;
        w.resize(640, 400);
        w.show();
        QTest::qWait(50);
        w.seedLibrary();
        w.table()->selectRow(7);
        const QString before = w.table()->item(7, 0)->text();
        w.likeAction()->trigger();                   // 与真人右键同一条 triggered 路径
        const QString after = w.table()->item(7, 0)->text();
        QCOMPARE(after, "♥ " + before);
        w.likeAction()->trigger();                   // 幂等：不叠加第二个 ♥
        QCOMPARE(w.table()->item(7, 0)->text(), after);
    }
    // 附带断言：移除 action + 双击进最近播放
    void remove_and_recent() {
        MusicLibrary w;
        w.resize(640, 400);
        w.show();
        QTest::qWait(50);
        w.seedLibrary();
        w.table()->selectRow(2);
        w.removeAction()->trigger();
        QCOMPARE(w.table()->rowCount(), 49);
        QCOMPARE(w.recentList()->count(), 0);
        w.pushRecent("Track 3");                     // 双击的同一入口
        QCOMPARE(w.recentList()->count(), 1);
        QCOMPARE(w.recentList()->item(0)->text(), QString("Track 3"));
    }
    // 验收③：树三级层级 expandAll / collapse 后展开状态断言
    void tree_expand_collapse() {
        MusicLibrary w;
        w.resize(640, 400);
        w.show();
        QTest::qWait(50);
        w.seedLibrary();
        auto *tree = w.tree();
        QCOMPARE(tree->topLevelItemCount(), 5);           // 5 位艺术家
        QCOMPARE(tree->topLevelItem(0)->childCount(), 2); // 每位 2 张专辑
        QCOMPARE(tree->topLevelItem(0)->child(0)->childCount(), 5); // 每专辑 5 曲
        tree->expandAll();
        QVERIFY(tree->topLevelItem(0)->isExpanded());
        QVERIFY(tree->topLevelItem(0)->child(0)->isExpanded());
        tree->collapseAll();
        QVERIFY(!tree->topLevelItem(0)->isExpanded());
    }
};

QTEST_MAIN(MusicTest)
#include "test_music.moc"
