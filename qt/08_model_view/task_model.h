#pragma once
// 08 · 自定义任务模型：QAbstractListModel 三角色 + setData 勾选通知
#include <QAbstractListModel>
#include <QVector>

struct Task {
    QString title;
    bool done = false;
    int priority = 0;
};

class TaskModel : public QAbstractListModel {
    Q_OBJECT
public:
    // 自定义角色：视图按角色要数据，而不是按列
    enum Roles {
        TitleRole = Qt::UserRole + 1,
        DoneRole,
        PriorityRole
    };
    Q_ENUM(Roles)

    int rowCount(const QModelIndex &parent = {}) const override {
        return parent.isValid() ? 0 : m_tasks.size();
    }

    // data 是模型的核心：一个索引 × 一个角色 = 一个值
    QVariant data(const QModelIndex &ix, int role) const override {
        if (!ix.isValid() || ix.row() >= m_tasks.size()) return {};
        const Task &t = m_tasks[ix.row()];
        switch (role) {
        case Qt::DisplayRole:  return t.title + (t.done ? "  ✓" : "");
        case Qt::EditRole:     return t.title;
        case Qt::CheckStateRole: return t.done ? Qt::Checked : Qt::Unchecked;
        case TitleRole:        return t.title;
        case DoneRole:         return t.done;
        case PriorityRole:     return t.priority;
        }
        return {};
    }

    // 勾选与改名都走 setData：写完必须发 dataChanged，视图才知道要刷新
    bool setData(const QModelIndex &ix, const QVariant &value, int role) override {
        if (!ix.isValid() || ix.row() >= m_tasks.size()) return false;
        Task &t = m_tasks[ix.row()];
        if (role == Qt::CheckStateRole || role == DoneRole) {
            t.done = (value == Qt::Checked) || value.toBool();
        } else if (role == Qt::EditRole || role == TitleRole) {
            t.title = value.toString();
        } else if (role == PriorityRole) {
            t.priority = value.toInt();
        } else {
            return false;
        }
        emit dataChanged(ix, ix, {role});
        return true;
    }

    Qt::ItemFlags flags(const QModelIndex &ix) const override {
        return QAbstractListModel::flags(ix) | Qt::ItemIsUserCheckable;
    }

    // 批量插入包在 beginInsertRows/endInsertRows 之间——视图靠这对钩子保持同步
    void addTasks(const QVector<Task> &tasks) {
        if (tasks.isEmpty()) return;
        beginInsertRows({}, m_tasks.size(), m_tasks.size() + tasks.size() - 1);
        m_tasks += tasks;
        endInsertRows();
    }

    QHash<int, QByteArray> roleNames() const override {
        return {{TitleRole, "title"}, {DoneRole, "done"}, {PriorityRole, "priority"}};
    }

private:
    QVector<Task> m_tasks;
};
