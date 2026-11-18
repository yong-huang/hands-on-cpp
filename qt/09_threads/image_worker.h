#pragma once
// 09 · 图片工人：线程记录器 + QtConcurrent 非并发批量缩放（可取消）
#include <QAtomicInt>
#include <QFuture>
#include <QImage>
#include <QMutex>
#include <QThread>
#include <QVector>
#include <QtConcurrent>
#include <atomic>

// 记录每张图在哪个线程被处理：验收的核心证据采集器（线程安全）
class ThreadRecorder {
public:
    void record(QThread *t) {
        QMutexLocker lk(&m_mutex);
        m_threads.append(t);
    }
    QVector<QThread *> threads() const {
        QMutexLocker lk(&m_mutex);
        return m_threads;
    }
    void clear() {
        QMutexLocker lk(&m_mutex);
        m_threads.clear();
    }
private:
    mutable QMutex m_mutex;  // const 方法 threads() 里也要加锁
    QVector<QThread *> m_threads;
};

// 批量缩放：QtConcurrent::map 非阻塞返回 QFuture，元素分派到线程池并行执行。
// 每张开工前查取消旗标；slowMs>0 时人为放慢（给取消测试留窗口）。
inline QFuture<void> startBatch(QVector<QImage> &images, int targetW,
                                ThreadRecorder *rec,
                                std::atomic<bool> *cancel = nullptr,
                                QAtomicInt *doneCount = nullptr,
                                int slowMs = 0) {
    return QtConcurrent::map(images,
        [targetW, rec, cancel, doneCount, slowMs](QImage &img) {
            if (cancel && cancel->load()) return;  // 取消点
            if (slowMs) QThread::msleep(slowMs);
            rec->record(QThread::currentThread());
            img = img.scaledToWidth(targetW);
            if (doneCount) doneCount->fetchAndAddRelaxed(1);
        });
}
