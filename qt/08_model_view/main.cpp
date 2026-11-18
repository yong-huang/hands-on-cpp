// 08 · 任务清单 demo：QListView + 正则过滤 + 优先级排序，全程程序化驱动
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QImage>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include "task_model.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    TaskModel model;
    for (int i = 0; i < 200; ++i)
        model.addTasks({{QString("任务 %1").arg(i), false, i % 5}});

    QSortFilterProxyModel proxy;
    proxy.setSourceModel(&model);
    proxy.setSortRole(TaskModel::PriorityRole);

    QWidget w;
    w.setWindowTitle("task_list");
    w.resize(420, 320);
    auto *search = new QLineEdit(&w);
    search->setPlaceholderText("过滤标题…");
    auto *view = new QListView(&w);
    view->setModel(&proxy);
    auto *sortBtn = new QPushButton("按优先级排序", &w);
    auto *lay = new QVBoxLayout(&w);
    lay->addWidget(search);
    lay->addWidget(view);
    lay->addWidget(sortBtn);

    // 搜索框 → 正则过滤（不区分大小写），视图只认 proxy
    QObject::connect(search, &QLineEdit::textChanged, &proxy,
                     [&, search](const QString &t) {
                         QRegularExpression re(QRegularExpression::escape(t),
                                               QRegularExpression::CaseInsensitiveOption);
                         proxy.setFilterRegularExpression(re);
                     });
    // 排序按钮：按优先级降序；proxy 上 setData 会自动映射回源模型
    w.connect(sortBtn, &QPushButton::clicked, [&] {
        proxy.sort(0, Qt::DescendingOrder);
        const QModelIndex top = proxy.index(0, 0);
        qDebug().noquote() << QString("sort: top priority=%1")
                                  .arg(proxy.data(top, TaskModel::PriorityRole).toInt());
    });
    // 勾选：视图复选框点击最终调 model.setData(CheckStateRole) → dataChanged
    QObject::connect(&model, &QAbstractItemModel::dataChanged, &w,
                     [&model, &proxy](const QModelIndex &tl, const QModelIndex &br) {
                         if (tl == br)
                             qDebug().noquote() << QString("dataChanged row=%1 done=%2")
                                                        .arg(tl.row())
                                                        .arg(proxy.data(proxy.mapFromSource(tl),
                                                                        TaskModel::DoneRole).toBool() ? "true" : "false");
                     });

    QTimer::singleShot(600, [&] {
        search->setText("任务 1");          // 命中 任务 1 / 任务 10~19 / 任务 100~199 = 111 条
        proxy.sort(0, Qt::DescendingOrder);
        view->setCurrentIndex(proxy.index(0, 0));
        proxy.setData(proxy.index(0, 0), true, TaskModel::DoneRole);  // 勾选最高优先级
        int visible = proxy.rowCount();
        qDebug().noquote() << QString("assert: filter visible=%1").arg(visible);
    });
    QTimer::singleShot(1300, [&] {
        QDir().mkpath("logs");
        QImage img = w.grab().toImage();
        bool ok = img.save("logs/model_view.png");
        qDebug().noquote() << QString("assert: grab %1x%2 saved=%3")
                                  .arg(img.width()).arg(img.height())
                                  .arg(ok ? "true" : "false");
        app.exit(ok ? 0 : 1);
    });
    QTimer::singleShot(1800, [&] { app.exit(2); });
    w.show();
    return app.exec();
}
