// 09 · 多线程验收：工作线程指针 / finished 回主线程 / 取消与 UI 不卡
#include <QTest>
#include <atomic>
#include "batch_window.h"

class ThreadsTest : public QObject {
    Q_OBJECT
private slots:
    // 验收①：10 张图并发缩放，处理线程全部 ≠ 主线程
    void workers_run_off_main_thread() {
        BatchWindow w;
        w.resize(420, 360);
        w.show();
        QTest::qWait(50);
        const QThread *mainThread = QThread::currentThread();
        w.startBatch(200);
        QElapsedTimer t;
        t.start();
        while (!w.allDone() && t.elapsed() < 10000) QTest::qWait(20);  // 自旋等待不锁事件循环
        QVERIFY(w.allDone());
        const QVector<QThread *> threads = w.recorder().threads();
        QCOMPARE(threads.size(), 10);
        for (QThread *th : threads)
            QVERIFY2(th != mainThread, "处理线程不应是主线程");
    }
    // 验收②：finished 信号触发的主线程槽，其运行线程 == 主线程
    void finished_slot_runs_on_main_thread() {
        BatchWindow w;
        w.resize(420, 360);
        w.show();
        QTest::qWait(50);
        const QThread *mainThread = QThread::currentThread();
        QThread *slotThread = nullptr;
        bool finished = false;
        connect(&w, &BatchWindow::batchFinished, [&] {
            slotThread = QThread::currentThread();
            finished = true;
        });
        w.startBatch(200);
        QElapsedTimer t;
        t.start();
        while (!finished && t.elapsed() < 10000) QTest::qWait(20);
        QVERIFY(finished);
        QVERIFY(slotThread != nullptr);
        QCOMPARE(slotThread, mainThread);   // 通知槽准确落在主线程
    }
    // 验收③：中途取消生效（处理数 < 总数）且后台跑着时主窗口仍响应
    // 关键前提：把线程池并发压到 2——默认并发 ≈ 全部图片同时开工，取消就永远来不及
    void cancel_and_ui_responsiveness() {
        QThreadPool::globalInstance()->setMaxThreadCount(2);
        BatchWindow w;
        w.resize(420, 360);
        w.show();
        QTest::qWait(50);
        w.startBatch(200, /*slowMs=*/40);   // 每张放慢 40ms，留出取消窗口
        QTest::qWait(120);                  // 处理进行中…
        w.probe();                          // 主线程探针：此时应立即执行
        QVERIFY(w.probed());                // 主线程没被后台任务锁住
        w.requestCancel();                  // 与取消按钮同一入口
        bool finished = false;
        connect(&w, &BatchWindow::batchFinished, [&] { finished = true; });
        QElapsedTimer t;
        t.start();
        while (!finished && t.elapsed() < 10000) QTest::qWait(20);
        QVERIFY(finished);
        // 2 线程 × 40ms/张：取消时约 3-4 张已处理，其余被旗标跳过
        const int processed = w.recorder().threads().size();
        QVERIFY2(processed < 10, "取消应让部分图片跳过处理");
        QVERIFY2(processed >= 1, "取消前至少应处理 1 张");
        qDebug().noquote() << QString("cancel: processed=%1/10").arg(processed);
        QThreadPool::globalInstance()->setMaxThreadCount(QThread::idealThreadCount());
    }
};

QTEST_MAIN(ThreadsTest)
#include "test_threads.moc"
