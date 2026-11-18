// 08 · Model/View 验收：万行过滤排序 / setData 勾选通知 / 插入性能对比
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QSortFilterProxyModel>
#include <QTableWidget>
#include <QTest>
#include "task_model.h"

class ModelViewTest : public QObject {
    Q_OBJECT
private slots:
    // 验收①：万行 + 正则过滤 → proxy rowCount 与首尾内容断言
    void filter_and_sort_over_10k() {
        TaskModel model;
        for (int i = 0; i < 10000; ++i)
            model.addTasks({{QString("任务 %1").arg(i), false, i % 10}});
        QSortFilterProxyModel proxy;
        proxy.setSourceModel(&model);
        proxy.setFilterRegularExpression(QRegularExpression("任务 4\\d\\d$"));  // 400~499
        QCOMPARE(model.rowCount(), 10000);
        QCOMPARE(proxy.rowCount(), 100);                       // 恰好 100 行
        const QModelIndex first = proxy.index(0, 0);
        const QModelIndex last = proxy.index(99, 0);
        QVERIFY(proxy.data(first, Qt::DisplayRole).toString().contains("任务 4"));
        QCOMPARE(proxy.data(first, TaskModel::TitleRole).toString(), QString("任务 400"));
        QCOMPARE(proxy.data(last, TaskModel::TitleRole).toString(), QString("任务 499"));

        // 排序：按优先级降序，首行优先级必须是过滤结果里的最大值 9
        // （400~499 里 i%10==9 的行——409/419/…/499——优先级同为 9，稳定排序取 409）
        proxy.setSortRole(TaskModel::PriorityRole);
        proxy.sort(0, Qt::DescendingOrder);
        QCOMPARE(proxy.data(proxy.index(0, 0), TaskModel::PriorityRole).toInt(), 9);
        QVERIFY(proxy.data(proxy.index(0, 0), TaskModel::TitleRole).toString()
                    .contains("任务 4"));
    }
    // 验收②：setData 勾选 → dataChanged 被 QSignalSpy 捕获，读回一致
    void setdata_notifies_datachanged() {
        TaskModel model;
        model.addTasks({{"写周报", false, 3}, {"code review", false, 5}});
        QSortFilterProxyModel proxy;
        proxy.setSourceModel(&model);
        QSignalSpy spy(&model, &QAbstractItemModel::dataChanged);
        const QModelIndex proxyIx = proxy.index(0, 0);
        QVERIFY(proxy.setData(proxyIx, true, TaskModel::DoneRole));   // 经 proxy 写，自动映射回源
        QCOMPARE(spy.count(), 1);
        const QModelIndex srcIx = proxy.mapToSource(proxyIx);
        QCOMPARE(model.data(srcIx, TaskModel::DoneRole).toBool(), true);   // 读回一致
        QCOMPARE(model.data(srcIx, Qt::CheckStateRole).value<Qt::CheckState>(),
                 Qt::Checked);
        QCOMPARE(model.data(srcIx, Qt::DisplayRole).toString(), QString("写周报  ✓"));
    }
    // 验收③：万行插入计时 <200ms；与 QTableWidget 同规模对比落盘
    void insert_performance_vs_tablewidget() {
        // Model/View 路径
        TaskModel model;
        QVector<Task> tasks;
        tasks.reserve(10000);
        for (int i = 0; i < 10000; ++i)
            tasks.push_back({QString("任务 %1").arg(i), false, i % 10});
        QElapsedTimer t1;
        t1.start();
        model.addTasks(tasks);
        const qint64 modelMs = t1.elapsed();

        // item 控件路径：同规模 QTableWidget 逐格建对象
        QTableWidget table(10000, 3);
        QElapsedTimer t2;
        t2.start();
        for (int r = 0; r < 10000; ++r) {
            table.setItem(r, 0, new QTableWidgetItem(QString("任务 %1").arg(r)));
            table.setItem(r, 1, new QTableWidgetItem("3:00"));
            table.setItem(r, 2, new QTableWidgetItem("p" + QString::number(r % 10)));
        }
        const qint64 tableMs = t2.elapsed();
        qDebug().noquote() << QString("perf: model=%1ms table=%2ms (比例 %3x)")
                                  .arg(modelMs).arg(tableMs)
                                  .arg(double(tableMs) / qMax(1.0, double(modelMs)), 0, 'f', 1);
        QVERIFY(modelMs < 200);          // 验收硬线
        QVERIFY(modelMs < tableMs);      // Model/View 复用结构，实测必然更快
    }
};

QTEST_MAIN(ModelViewTest)
#include "test_model.moc"
