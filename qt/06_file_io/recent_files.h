#pragma once
// 06 · 最近文件列表：QSettings 持久化 + 去重置顶 + 上限 5 条
#include <QSettings>
#include <QStringList>

// 依赖注入的 QSettings（测试传入临时 ini 路径，不污染用户真实配置）
class RecentFiles {
public:
    explicit RecentFiles(QSettings *settings) : m_s(settings) {}

    QStringList list() const { return m_s->value("recent/files").toStringList(); }

    void add(const QString &path) {
        QStringList l = list();
        l.removeAll(path);   // 去重：同一文件只留最新一条
        l.prepend(path);     // 置顶：最近使用的排最前
        while (l.size() > 5)
            l.removeLast();  // 上限 5 条
        m_s->setValue("recent/files", l);
    }

private:
    QSettings *m_s;
};
