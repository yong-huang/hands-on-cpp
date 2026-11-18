#pragma once
// 11 · 🏁 完整记事本 Notepad Pro：菜单/工具栏/状态栏 + 文件全流程 + 设置持久化
// 复用 qt/05 的 find_dialog.h（查找）与 qt/06 的 recent_files.h（最近文件），
// 两份头文件随本目录自包含分发（各实验独立编译）。
#include <QCloseEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QStatusBar>
#include <QTextEdit>
#include <QToolBar>
#include <functional>
#include "find_dialog.h"
#include "recent_files.h"

class Notepad : public QMainWindow {
    Q_OBJECT
public:
    enum class CloseChoice { Save, Discard, Cancel };

    // settingsPath 显式传入（默认 cwd 下 notepad.ini），测试用临时目录隔离
    explicit Notepad(const QString &settingsPath = "notepad.ini",
                     QWidget *parent = nullptr)
        : QMainWindow(parent) {
        m_settings = new QSettings(settingsPath, QSettings::IniFormat, this);
        m_recent = new RecentFiles(m_settings);

        m_edit = new QTextEdit(this);
        setCentralWidget(m_edit);

        // m_find 必须先于 buildMenus()/buildToolbar() 创建——菜单和工具栏都要连接它
        m_find = new FindDialog(this);
        connect(m_find, &FindDialog::findRequested, m_edit,
                [this](const QString &t, bool cs) {
                    QTextDocument::FindFlags f;
                    if (cs) f |= QTextDocument::FindCaseSensitively;
                    m_status->setText(m_edit->find(t, f) ? "已找到" : "未找到");
                });

        buildMenus();
        buildToolbar();
        statusBar()->addWidget(m_status = new QLabel("就绪", this));
        connect(m_edit->document(), &QTextDocument::modificationChanged, this,
                &Notepad::refreshTitle);

        const QRect geo = m_settings->value("window/geometry").toRect();
        if (geo.isValid()) setGeometry(geo);   // 重启恢复窗口几何
        refreshTitle();
    }

    // ---- 测试/演示注入点：offscreen 下静态对话框会阻塞，一律走钩子 ----
    void setAskSavePath(std::function<QString(QString)> h) { m_askSavePath = std::move(h); }
    void setAskOpenPath(std::function<QString()> h) { m_askOpenPath = std::move(h); }
    void setCloseChoice(std::function<CloseChoice()> h) { m_closeChoice = std::move(h); }

    // ---- 验收观察口 ----
    bool isDirty() const { return m_edit->document()->isModified(); }
    QString currentPath() const { return m_currentPath; }
    FindDialog *findDialog() const { return m_find; }
    QMenu *recentMenu() const { return m_recentMenu; }

public slots:
    void newFile() {
        if (!confirmDiscard()) return;
        m_edit->clear();
        m_edit->document()->setModified(false);
        m_currentPath.clear();
        refreshTitle();
    }
    void openFile(const QString &path) {
        if (!confirmDiscard()) return;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            m_status->setText(QString("打不开：%1").arg(path));
            return;
        }
        QTextStream in(&f);
        in.setEncoding(QStringConverter::Utf8);
        m_edit->setPlainText(in.readAll());
        m_edit->document()->setModified(false);  // setPlainText 会置脏，读入后清掉
        m_currentPath = path;
        m_recent->add(path);
        rebuildRecentMenu();
        refreshTitle();
        m_status->setText(QString("已打开 %1").arg(QFileInfo(path).fileName()));
    }
    void askOpen() {
        if (m_askOpenPath) { const QString p = m_askOpenPath(); if (!p.isEmpty()) openFile(p); }
        // 真人路径：QFileDialog::getOpenFileName(this, ...)（静态方法会阻塞，offscreen 不走）
    }
    bool saveFile() {
        if (m_currentPath.isEmpty()) return saveAsFile();
        return writeThrough(m_currentPath);
    }
    bool saveAsFile() {
        QString path;
        if (m_askSavePath) {
            path = m_askSavePath(m_currentPath);
            if (path.isEmpty()) return false;
        }
        // 真人路径：QFileDialog::getSaveFileName(this, ...)
        return path.isEmpty() ? false : writeThrough(path);
    }

protected:
    // closeEvent：先存几何（QRect），脏数据三选一（保存/丢弃/取消），取消 = ignore
    void closeEvent(QCloseEvent *e) override {
        m_settings->setValue("window/geometry", geometry());
        if (!isDirty()) { e->accept(); return; }
        CloseChoice choice = m_closeChoice ? m_closeChoice() : askCloseDialog();
        if (choice == CloseChoice::Save && saveFile()) { e->accept(); return; }
        if (choice == CloseChoice::Discard) { e->accept(); return; }
        e->ignore();
    }

private:
    enum class Ask { Save, Discard, Cancel };
    CloseChoice askCloseDialog() {
        const auto btn = QMessageBox::question(this, "未保存", "文档已修改，保存吗？",
                            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        return btn == QMessageBox::Save ? CloseChoice::Save
             : btn == QMessageBox::Discard ? CloseChoice::Discard : CloseChoice::Cancel;
    }
    // 关闭前询问：脏数据才问；丢弃与保存放行，取消拦下
    bool confirmDiscard() {
        if (!isDirty()) return true;
        const CloseChoice c = m_closeChoice ? m_closeChoice() : askCloseDialog();
        if (c == CloseChoice::Cancel) return false;
        if (c == CloseChoice::Save) return saveFile();
        return true;  // Discard
    }
    bool writeThrough(const QString &path) {
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
        QTextStream out(&f);
        out.setEncoding(QStringConverter::Utf8);
        out << m_edit->toPlainText();
        f.close();
        m_edit->document()->setModified(false);
        m_currentPath = path;
        m_recent->add(path);
        rebuildRecentMenu();
        refreshTitle();
        return true;
    }
    void refreshTitle() {
        const QString star = isDirty() ? "● " : "";
        const QString name = m_currentPath.isEmpty() ? "未命名" : QFileInfo(m_currentPath).fileName();
        setWindowTitle(star + name + " - Notepad Pro");
        m_status->setText(isDirty() ? "有未保存修改" : "就绪");
    }
    void buildMenus() {
        QMenu *fm = menuBar()->addMenu("文件(&F)");
        fm->addAction("新建", this, &Notepad::newFile, QKeySequence::New);
        fm->addAction("打开…", this, &Notepad::askOpen, QKeySequence::Open);
        fm->addAction("保存", this, &Notepad::saveFile, QKeySequence::Save);
        fm->addAction("另存为…", this, &Notepad::saveAsFile);
        m_recentMenu = fm->addMenu("最近打开");
        rebuildRecentMenu();
        fm->addSeparator();
        fm->addAction("退出", this, &QWidget::close, QKeySequence("Ctrl+Q"));
        QMenu *em = menuBar()->addMenu("编辑(&E)");
        em->addAction("查找…", m_find, qOverload<>(&QDialog::show), QKeySequence("Ctrl+F"));
    }
    void buildToolbar() {
        QToolBar *tb = addToolBar("main");
        tb->addAction("新建", this, &Notepad::newFile);
        tb->addAction("打开", this, &Notepad::askOpen);
        tb->addAction("保存", this, &Notepad::saveFile);
        tb->addAction("查找", m_find, qOverload<>(&QDialog::show));
    }
    void rebuildRecentMenu() {
        m_recentMenu->clear();
        const QStringList files = m_recent->list();
        for (const QString &f : files)
            m_recentMenu->addAction(f, this, [this, f] { openFile(f); });
        m_recentMenu->setEnabled(!files.isEmpty());
    }

    QTextEdit *m_edit;
    FindDialog *m_find;
    RecentFiles *m_recent;
    QSettings *m_settings;
    QMenu *m_recentMenu = nullptr;
    QLabel *m_status = nullptr;
    QString m_currentPath;
    std::function<QString(QString)> m_askSavePath;
    std::function<QString()> m_askOpenPath;
    std::function<CloseChoice()> m_closeChoice;
};
