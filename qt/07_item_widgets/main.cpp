// 07 · 音乐库 demo：填充 → 过滤 → 标记喜欢 → 进最近播放 → 截图
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QImage>
#include <QTimer>
#include "music_library.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    MusicLibrary w;
    w.setWindowTitle("music_library");
    w.resize(720, 480);
    w.show();

    QTimer::singleShot(600, [&] {
        w.seedLibrary();
        w.table()->selectRow(0);
        w.likeAction()->trigger();
        w.pushRecent(w.table()->item(0, 0)->text());
        w.searchBox()->setText("Track 3");
        int shown = 0;
        for (int r = 0; r < w.table()->rowCount(); ++r)
            if (!w.table()->isRowHidden(r)) ++shown;
        w.tree()->expandAll();
        qDebug().noquote() << QString("assert: rows=%1 liked=%2 shown=%3 recent=%4 treeTop=%5")
                                  .arg(w.table()->rowCount())
                                  .arg(w.table()->item(0, 0)->text().startsWith("♥ "))
                                  .arg(shown).arg(w.recentList()->count())
                                  .arg(w.tree()->topLevelItemCount());
    });
    QTimer::singleShot(1400, [&] {
        QDir().mkpath("logs");
        QImage img = w.grab().toImage();
        bool ok = img.save("logs/music.png");
        qDebug().noquote() << QString("assert: grab %1x%2 saved=%3")
                                  .arg(img.width()).arg(img.height())
                                  .arg(ok ? "true" : "false");
        app.exit(ok ? 0 : 1);
    });
    QTimer::singleShot(1900, [&] { app.exit(2); });
    return app.exec();
}
