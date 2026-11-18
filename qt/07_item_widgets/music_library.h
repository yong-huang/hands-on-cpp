#pragma once
// 07 · 本地音乐库：QSplitter 左树右表 + 最近播放列表 + 右键菜单（可编程触发）
#include <QAction>
#include <QColor>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QSplitter>
#include <QTableWidget>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWidget>

class MusicLibrary : public QWidget {
    Q_OBJECT
public:
    explicit MusicLibrary(QWidget *parent = nullptr) : QWidget(parent) {
        m_tree = new QTreeWidget(this);
        m_tree->setHeaderLabels({"艺术家", "专辑", "曲目"});
        auto *right = new QSplitter(Qt::Vertical, this);
        m_table = new QTableWidget(0, 3, right);
        m_table->setHorizontalHeaderLabels({"标题", "时长", "艺术家"});
        m_recent = new QListWidget(right);
        right->addWidget(m_table);
        right->addWidget(m_recent);

        m_search = new QLineEdit(this);
        m_search->setPlaceholderText("过滤标题…");
        auto *lay = new QVBoxLayout(this);
        auto *split = new QSplitter(Qt::Horizontal, this);
        split->addWidget(m_tree);
        split->addWidget(right);
        lay->addWidget(m_search);
        lay->addWidget(split);

        connect(m_search, &QLineEdit::textChanged, this, &MusicLibrary::applyFilter);
        connect(m_table, &QTableWidget::doubleClicked, this, [this](const QModelIndex &ix) {
            pushRecent(m_table->item(ix.row(), 0)->text());
        });

        // 右键菜单的 action 常驻创建：编程触发与真人触发走同一条 trigger 路径
        m_like = new QAction("标记喜欢", this);
        m_remove = new QAction("移除", this);
        connect(m_like, &QAction::triggered, this, [this] {
            const int row = m_table->currentRow();
            if (row >= 0) markLiked(row);
        });
        connect(m_remove, &QAction::triggered, this, [this] {
            const int row = m_table->currentRow();
            if (row >= 0) m_table->removeRow(row);
        });
        m_table->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(m_table, &QTableWidget::customContextMenuRequested, this,
                &MusicLibrary::showContextMenu);
    }

    // 填充：50 首 = 5 艺术家 × 2 专辑 × 5 曲目；树与表双写
    void seedLibrary() {
        const QStringList artists = {"王菲", "周杰伦", "Adele", "久石让", "Radiohead"};
        for (const QString &a : artists)
            for (int album = 0; album < 2; ++album)
                for (int song = 0; song < 5; ++song)
                    addSong(a, QString("Album %1").arg(album + 1),
                            QString("Track %1").arg(song + 1),
                            QString("%1:%2").arg(3 + song % 2).arg(10 + song, 2, 10, QChar('0')));
    }

    void addSong(const QString &artist, const QString &album,
                 const QString &title, const QString &duration) {
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        m_table->setItem(row, 0, new QTableWidgetItem(title));
        m_table->setItem(row, 1, new QTableWidgetItem(duration));
        m_table->setItem(row, 2, new QTableWidgetItem(artist));
        QTreeWidgetItem *a = findOrCreateChild(m_tree->invisibleRootItem(), artist);
        QTreeWidgetItem *al = findOrCreateChild(a, album);
        new QTreeWidgetItem(al, {title, duration, artist});
    }

    void applyFilter(const QString &kw) {
        int visible = 0;
        for (int r = 0; r < m_table->rowCount(); ++r) {
            const bool hit = m_table->item(r, 0)->text().contains(kw, Qt::CaseInsensitive);
            m_table->setRowHidden(r, !hit);
            if (hit) ++visible;
        }
        emit filterChanged(visible);
    }

    void pushRecent(const QString &title) { m_recent->insertItem(0, new QListWidgetItem(title)); }

    QTableWidget *table() const { return m_table; }
    QTreeWidget *tree() const { return m_tree; }
    QListWidget *recentList() const { return m_recent; }
    QLineEdit *searchBox() const { return m_search; }
    QAction *likeAction() const { return m_like; }
    QAction *removeAction() const { return m_remove; }

signals:
    void filterChanged(int visibleRows);

private slots:
    void showContextMenu(const QPoint &pos) {
        const int row = m_table->rowAt(pos.y());  // 视口 Y 坐标 → 行
        if (row < 0) return;
        m_table->selectRow(row);              // 右键即选中，action 操作 currentRow
        QMenu menu(this);
        menu.addAction(m_like);
        menu.addAction(m_remove);
        menu.exec(m_table->viewport()->mapToGlobal(pos));
    }

    void markLiked(int row) {
        auto *it = m_table->item(row, 0);
        if (!it->text().startsWith("♥ ")) {
            it->setText("♥ " + it->text());
            it->setBackground(QColor(255, 228, 225));
        }
    }

private:
    static QTreeWidgetItem *findOrCreateChild(QTreeWidgetItem *parent, const QString &text) {
        for (int i = 0; i < parent->childCount(); ++i)
            if (parent->child(i)->text(0) == text) return parent->child(i);
        return new QTreeWidgetItem(parent, {text});
    }
    QTreeWidget *m_tree;
    QTableWidget *m_table;
    QListWidget *m_recent;
    QLineEdit *m_search;
    QAction *m_like;
    QAction *m_remove;
};
