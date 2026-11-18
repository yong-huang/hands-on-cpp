#pragma once
// 05 · 主窗口：菜单挂五个标准对话框入口（只构造不 exec）+ 查找高亮
#include <QColorDialog>
#include <QFontDialog>
#include <QInputDialog>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QTextEdit>
#include "find_dialog.h"

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr) : QMainWindow(parent) {
        m_edit = new QTextEdit(this);
        m_edit->setPlainText("the quick brown fox jumps over the lazy dog.\n"
                             "Needle in a haystack. another needle here.");
        setCentralWidget(m_edit);

        auto *menu = menuBar()->addMenu("编辑(&E)");
        auto *actFind = menu->addAction("查找(&F)");
        actFind->setShortcut(QKeySequence("Ctrl+F"));
        menu->addAction("颜色…"); menu->addAction("字体…");
        menu->addAction("输入…"); menu->addAction("消息…");
        // 五个标准对话框此处只登记入口；真正弹出见各 connect（本实验只挂查找）。
        // 颜色/字体/输入/消息四个入口的 connect 是注释教学位：QColorDialog::getColor
        // 这类静态方法 exec 阻塞等人工输入，offscreen 下会挂死——一律实例化 + 编程 accept。

        m_find = new FindDialog(this);
        connect(actFind, &QAction::triggered, m_find, &FindDialog::show);  // 非模态
        connect(m_find, &FindDialog::findRequested, this, &MainWindow::onFind);
    }

    FindDialog *findDialog() const { return m_find; }
    QString lastQuery() const { return m_lastQuery; }
    bool lastFound() const { return m_lastFound; }
    QColor lastColor() const { return m_lastColor; }
    void probeUi() { m_lastFound = m_edit->find("needle"); }  // 编程触发的探针槽

public slots:
    void onFind(const QString &text, bool caseSensitive) {
        m_lastQuery = text;
        QTextDocument::FindFlags flags;
        if (caseSensitive) flags |= QTextDocument::FindCaseSensitively;
        m_lastFound = m_edit->find(text, flags);  // 命中即选中高亮
    }
    void pickColorProgrammatically() {
        // 非静态路径：实例化 + setCurrentColor + accept()，零人工点击
        QColorDialog dlg(this);
        dlg.setCurrentColor(QColor(0, 102, 204));
        dlg.accept();
        m_lastColor = dlg.selectedColor();
    }

private:
    QTextEdit *m_edit;
    FindDialog *m_find;
    QString m_lastQuery;
    bool m_lastFound = false;
    QColor m_lastColor;
};
