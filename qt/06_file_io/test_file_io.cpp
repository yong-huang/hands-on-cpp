// 06 · 文件 IO 验收：文本往返 / 二进制往返与版本 / QSettings 与最近文件
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include "file_io.h"
#include "recent_files.h"

class FileIoTest : public QObject {
    Q_OBJECT
private slots:
    // 验收①：QTextStream 显式 UTF-8 —— 中文多行 round-trip 逐字符一致
    void text_utf8_roundtrip() {
        QTemporaryDir dir;
        const QString path = dir.filePath("note.txt");
        const QString content = QString::fromUtf8("第一行：中文内容 ✓\n第二行：täst\n");
        QVERIFY(FileIo::saveText(path, content));
        const QString back = FileIo::loadText(path);
        QCOMPARE(back, content);  // 含多字节字符与换行的逐字符一致
    }
    // 验收②：QDataStream 基本类型+容器 round-trip；同版本参数是往返可读的前提
    void binary_roundtrip_and_version() {
        QTemporaryDir dir;
        const QString path = dir.filePath("data.bin");
        FileIo::BinaryBlob b;
        b.value = 3.14159;
        b.items = {"α", "beta", "三"};
        QVERIFY(FileIo::saveBinary(path, b));
        FileIo::BinaryBlob r;
        QVERIFY(FileIo::loadBinary(path, r));
        QCOMPARE(r.magic, b.magic);
        QCOMPARE(r.value, b.value);
        QCOMPARE(r.items, b.items);

        // 版本兼容实验（记录口径）：写出方 Qt_6_0、读取方故意降级 Qt_5_15——
        // 基本类型布局稳定仍可读，但复杂结构可能漂移；生产代码两端必须同一 setVersion。
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QDataStream old(&f);
        old.setVersion(QDataStream::Qt_5_15);
        qint32 magic = 0;
        old >> magic;
        QCOMPARE(magic, qint32(0x4D455348));  // 实测：头部整数跨版本可读
        qDebug() << "cross-version read of magic: OK（基本类型布局稳定，复杂结构仍需同版本）";
    }
    // 验收③：QSettings（临时 ini 隔离）几何往返 + 最近文件去重置顶上限
    void settings_and_recent_files() {
        QTemporaryDir dir;
        const QString ini = dir.filePath("settings.ini");
        {
            QSettings s(ini, QSettings::IniFormat);
            const QRect geo(100, 80, 640, 480);
            s.setValue("window/geometry", geo);
            s.sync();
        }
        {
            QSettings s(ini, QSettings::IniFormat);
            QCOMPARE(s.value("window/geometry").toRect(), QRect(100, 80, 640, 480));
        }
        // 最近文件：去重置顶 + 上限 5
        QSettings s(ini, QSettings::IniFormat);
        RecentFiles recent(&s);
        recent.add("/a.txt");
        recent.add("/b.txt");
        recent.add("/a.txt");                     // 重复：应置顶且只留一条
        const QStringList expected{"/a.txt", "/b.txt"};  // 花括号列表含逗号会劈开 QCOMPARE 宏，先具名
        QCOMPARE(recent.list(), expected);
        recent.add("/c.txt");
        recent.add("/d.txt");
        recent.add("/e.txt");
        recent.add("/f.txt");                     // 第 6 条：挤掉最旧的 /b.txt
        QCOMPARE(recent.list().size(), 5);
        QCOMPARE(recent.list().front(), QString("/f.txt"));
        QVERIFY(!recent.list().contains("/b.txt"));
    }
};

QTEST_MAIN(FileIoTest)
#include "test_file_io.moc"
