#pragma once
// 10 · 绘图板画布：QPixmap 双缓冲 + 鼠标轨迹 + undo + 保存 PNG
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QVector>
#include <QWidget>

class Canvas : public QWidget {
    Q_OBJECT
public:
    explicit Canvas(QWidget *parent = nullptr) : QWidget(parent) {
        setAttribute(Qt::WA_MouseTracking);  // 按住不松也要收到 move 事件
        setMinimumSize(300, 200);
        clear();
    }

    // 双缓冲：QPixmap 是画布内容的常驻副本，paintEvent 只做"贴图"一件事
    void clear() {
        m_buffer = QPixmap(size());
        m_buffer.fill(Qt::white);
        m_strokes.clear();
        m_current.clear();
        update();
    }

    void undo() {
        if (m_strokes.isEmpty()) return;
        m_strokes.removeLast();
        redrawAll();
    }

    bool saveToFile(const QString &path) const { return m_buffer.save(path); }

    void setPenColor(const QColor &c) { m_color = c; }
    QColor penColor() const { return m_color; }

protected:
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton) {
            m_last = e->pos();
            m_current = {QLineF(m_last, m_last)};  // 单点也是一笔
        }
    }

    void mouseMoveEvent(QMouseEvent *e) override {
        if (m_current.isEmpty()) return;
        const QLineF seg(m_last, e->pos());
        m_current.append(seg);
        QPainter p(&m_buffer);                 // 增量画进缓冲，屏幕不必重画历史
        p.setPen(pen());
        p.drawLine(seg);
        m_last = e->pos();
        update();
    }

    void mouseReleaseEvent(QMouseEvent *e) override {
        if (!m_current.isEmpty()) {
            m_strokes.append(m_current);       // 抬笔 = 一笔入历史（undo 的单位）
            m_current.clear();
        }
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.drawPixmap(0, 0, m_buffer);          // paintEvent 全量重绘 = 贴缓冲
    }

    // resize：新白底 + 旧内容原位贴回——放大不丢已画内容
    void resizeEvent(QResizeEvent *e) override {
        if (!m_buffer.isNull() && m_buffer.size() != e->size()) {
            QPixmap fresh(e->size());
            fresh.fill(Qt::white);
            QPainter p(&fresh);
            p.drawPixmap(0, 0, m_buffer);
            m_buffer = fresh;
            redrawAll();
        }
        QWidget::resizeEvent(e);
    }

private:
    QPen pen() const {
        QPen p(m_color);
        p.setWidth(m_width);
        p.setCapStyle(Qt::RoundCap);
        p.setJoinStyle(Qt::RoundJoin);
        return p;
    }
    // 全量重绘：白底 + 历史各笔 + 当前笔（undo 后走这里）
    void redrawAll() {
        m_buffer.fill(Qt::white);
        QPainter p(&m_buffer);
        p.setPen(pen());
        for (const auto &stroke : m_strokes)
            for (const QLineF &seg : stroke) p.drawLine(seg);
        for (const QLineF &seg : m_current) p.drawLine(seg);
        update();
    }

    QPixmap m_buffer;                       // 常驻缓冲（双缓冲的"后"面）
    QVector<QVector<QLineF>> m_strokes;     // 已完成笔画（undo 单位）
    QVector<QLineF> m_current;              // 正在画的笔画
    QPoint m_last;
    QColor m_color = Qt::black;
    int m_width = 4;
};
