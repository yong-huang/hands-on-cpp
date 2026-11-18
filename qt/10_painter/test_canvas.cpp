// 10 · 绘图板验收：像素级画线断言 / 保存与 undo / resize 内容保留
#include <QTest>
#include "canvas.h"

class CanvasTest : public QObject {
    Q_OBJECT
private slots:
    // 验收①：合成拖拽画一条横线 → 线上像素 ≠ 白、线外 == 白（像素级断言）
    void stroke_paints_pixels() {
        Canvas c;
        c.resize(400, 300);
        c.show();
        QTest::qWait(50);
        // 合成拖拽：按下 (50,50) → 移动到 (200,50) → 抬起（NoAntialias 保证像素确定）
        QTest::mousePress(&c, Qt::LeftButton, Qt::NoModifier, QPoint(50, 50));
        for (int x = 60; x <= 200; x += 10)
            QTest::mouseMove(&c, QPoint(x, 50));
        QTest::mouseRelease(&c, Qt::LeftButton, Qt::NoModifier, QPoint(200, 50));
        QTest::qWait(50);   // 等 paintEvent 派发
        const QImage img = c.grab().toImage();
        QCOMPARE(img.pixelColor(125, 50), QColor(Qt::black));   // 线中央：黑
        QCOMPARE(img.pixelColor(125, 150), QColor(Qt::white));  // 线外 100px：白
        QCOMPARE(img.pixelColor(125, 51), QColor(Qt::black));   // 笔宽 4：y=48~52 覆盖
    }
    // 验收②：保存 PNG → 重载尺寸一致；undo 一步回到前一状态（像素级）
    void save_and_undo_restores() {
        Canvas c;
        c.resize(400, 300);
        c.show();
        QTest::qWait(50);
        drawHorizontal(&c, 50);
        const QImage before = c.grab().toImage();
        const QString path = "logs/stroke.png";
        QVERIFY(c.saveToFile(path));
        const QImage reloaded(path);
        QCOMPARE(reloaded.size(), before.size());   // 尺寸一致

        // 第二笔 + undo：撤回后第二笔区域恢复白，第一笔仍在
        drawHorizontal(&c, 150);
        QVERIFY(c.grab().toImage().pixelColor(125, 150) == QColor(Qt::black));
        c.undo();
        const QImage afterUndo = c.grab().toImage();
        QCOMPARE(afterUndo.pixelColor(125, 150), QColor(Qt::white));  // 第二笔消失
        QCOMPARE(afterUndo.pixelColor(125, 50), QColor(Qt::black));   // 第一笔保留
        QCOMPARE(afterUndo.size(), before.size());
    }
    // 验收③：resize 放大后旧内容保留（双缓冲不丢内容）
    void resize_preserves_content() {
        Canvas c;
        c.resize(400, 300);
        c.show();
        QTest::qWait(50);
        drawHorizontal(&c, 50);
        c.resize(600, 400);
        QTest::qWait(50);
        const QImage img = c.grab().toImage();
        QCOMPARE(img.size(), QSize(600, 400));
        QCOMPARE(img.pixelColor(125, 50), QColor(Qt::black));  // 旧线还在原位
        QCOMPARE(img.pixelColor(500, 300), QColor(Qt::white)); // 新增区域是空白
    }

private:
    static void drawHorizontal(Canvas *c, int y) {
        QTest::mousePress(c, Qt::LeftButton, Qt::NoModifier, QPoint(50, y));
        for (int x = 60; x <= 200; x += 10)
            QTest::mouseMove(c, QPoint(x, y));
        QTest::mouseRelease(c, Qt::LeftButton, Qt::NoModifier, QPoint(200, y));
        QTest::qWait(30);
    }
};

QTEST_MAIN(CanvasTest)
#include "test_canvas.moc"
