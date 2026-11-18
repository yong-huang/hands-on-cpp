// 06 · 文件 IO demo：写中文文本 → 读回显示 → 写二进制 → 最近文件 ini → 截图
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <QTextEdit>
#include "file_io.h"
#include "recent_files.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QTextEdit w;
    w.setWindowTitle("file_io");
    w.resize(420, 260);
    w.show();

    QTimer::singleShot(500, [&] {
        QDir().mkpath("logs");
        // 文本路径：中文写入 → 读回
        const QString text = QString::fromUtf8("实验 06：文件 IO\n中文内容保持原样 ✓\n");
        FileIo::saveText("logs/demo_note.txt", text);
        w.setPlainText(FileIo::loadText("logs/demo_note.txt"));
        bool textOk = FileIo::loadText("logs/demo_note.txt") == text;
        // 二进制路径
        FileIo::BinaryBlob b;
        b.value = 2.71828;
        b.items = {"one", "二", "Ⅲ"};
        FileIo::saveBinary("logs/demo_data.bin", b);
        FileIo::BinaryBlob r;
        FileIo::loadBinary("logs/demo_data.bin", r);
        bool binOk = r.value == b.value && r.items == b.items;
        // QSettings ini：最近文件去重置顶
        QTemporaryDir dir;
        QSettings s(dir.filePath("recent.ini"), QSettings::IniFormat);
        RecentFiles recent(&s);
        recent.add("/x.txt");
        recent.add("/y.txt");
        recent.add("/x.txt");
        qDebug().noquote() << QString("assert: textOk=%1 binOk=%2 recent=%3")
                                  .arg(textOk).arg(binOk).arg(recent.list().join(","));
    });
    QTimer::singleShot(1200, [&] {
        QDir().mkpath("logs");
        QImage img = w.grab().toImage();
        bool ok = img.save("logs/file_io.png");
        qDebug().noquote() << QString("assert: grab %1x%2 saved=%3")
                                  .arg(img.width()).arg(img.height())
                                  .arg(ok ? "true" : "false");
        app.exit(ok ? 0 : 1);
    });
    QTimer::singleShot(1700, [&] { app.exit(2); });
    return app.exec();
}
