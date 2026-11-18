#pragma once
// 09 · 批量窗口：10 行进度条 + QFutureWatcher 回主线程刷新
#include <QFutureWatcher>
#include <QImage>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include "image_worker.h"

class BatchWindow : public QWidget {
    Q_OBJECT
public:
    explicit BatchWindow(QWidget *parent = nullptr) : QWidget(parent) {
        auto *lay = new QVBoxLayout(this);
        for (int i = 0; i < 10; ++i) {
            auto *row = new QHBoxLayout();
            auto *lab = new QLabel(QString("图片 %1").arg(i + 1), this);
            auto *bar = new QProgressBar(this);
            bar->setRange(0, 1);          // 每张图一个"完成位"
            bar->setValue(0);
            row->addWidget(lab);
            row->addWidget(bar);
            lay->addLayout(row);
            m_bars.append(bar);
        }
        m_status = new QLabel("待开始", this);
        m_cancelBtn = new QPushButton("取消", this);
        lay->addWidget(m_status);
        lay->addWidget(m_cancelBtn);

        m_watcher = new QFutureWatcher<void>(this);
        // watcher 的信号在主线程触发：这里就是"回主线程"的落点。
        // progressValue 是"已完成张数"（不是行号），语义 = 填亮前 v 根进度条
        connect(m_watcher, &QFutureWatcher<void>::progressValueChanged, this,
                [this](int v) {
                    for (int i = 0; i < v && i < m_bars.size(); ++i)
                        m_bars[i]->setValue(1);
                });
        connect(m_watcher, &QFutureWatcher<void>::finished, this, &BatchWindow::onFinished);
        connect(m_cancelBtn, &QPushButton::clicked, this, [this] { m_cancel = true; });
    }

    void startBatch(int targetW = 200, int slowMs = 0) {
        m_rec.clear();
        m_cancel = false;
        m_doneCount = 0;
        for (QProgressBar *b : m_bars) b->setValue(0);
        m_images.clear();
        for (int i = 0; i < 10; ++i)
            m_images.append(genImage(800, 600, i));
        m_status->setText("处理中…");
        // ::startBatch：全局自由函数（成员同名会遮蔽它，须显式全局限定）
        m_watcher->setFuture(::startBatch(m_images, targetW, &m_rec,
                                          &m_cancel, &m_doneCount, slowMs));
    }

    bool allDone() const {
        for (QProgressBar *b : m_bars) if (b->value() < b->maximum()) return false;
        return true;
    }
    const ThreadRecorder &recorder() const { return m_rec; }
    bool cancelRequested() const { return m_cancel; }
    void requestCancel() { m_cancel = true; }   // 与取消按钮同一入口

    // 主线程探针：验收"后台跑着，主窗口仍响应"
    void probe() { m_probed = true; }
    bool probed() const { return m_probed; }

signals:
    void batchFinished();

private slots:
    void onFinished() {
        const bool cancelled = m_cancel.load();
        if (!cancelled)  // 正常收尾才全亮；取消态保持部分完成的样子
            for (QProgressBar *b : m_bars) b->setValue(1);
        m_status->setText(cancelled ? "已取消" : "全部完成");
        emit batchFinished();
    }

private:
    static QImage genImage(int w, int h, int seed) {
        QImage img(w, h, QImage::Format_RGB32);
        img.fill(QColor(30 * seed % 256, 100, 200 - seed * 15));
        return img;
    }
    QVector<QImage> m_images;
    QVector<QProgressBar *> m_bars;
    QFutureWatcher<void> *m_watcher;
    QLabel *m_status;
    QPushButton *m_cancelBtn;
    ThreadRecorder m_rec;
    std::atomic<bool> m_cancel{false};
    QAtomicInt m_doneCount;
    bool m_probed = false;
};
