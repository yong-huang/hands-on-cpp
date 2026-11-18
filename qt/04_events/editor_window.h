#pragma once
// 04 · 编辑器雏形：事件日志 / eventFilter 拦截 Tab / closeEvent 脏数据确认 / QShortcut
#include <QCloseEvent>
#include <QKeyEvent>
#include <QMessageBox>
#include <QShortcut>
#include <QTextEdit>
#include <QVector>
#include <QWidget>
#include <functional>

class EditorWindow : public QWidget {
    Q_OBJECT
public:
    explicit EditorWindow(QWidget *parent = nullptr) : QWidget(parent) {
        m_edit = new QTextEdit(this);
        m_edit->setFocus();
        // 过滤器装在文本框上：发给它的一切事件都先经过本类的 eventFilter
        m_edit->installEventFilter(this);
        connect(m_edit, &QTextEdit::textChanged, this, [this] { m_dirty = true; });
        // QShortcut 是窗口级快捷键：不走控件焦点链，Ctrl+S 无论焦点在哪都触发
        auto *save = new QShortcut(QKeySequence("Ctrl+S"), this);
        connect(save, &QShortcut::activated, this, [this] {
            m_eventLog << "Shortcut:Ctrl+S";
            m_dirty = false;  // 演示语义：保存即清除脏标记
        });
    }

    bool isDirty() const { return m_dirty; }
    QTextEdit *edit() const { return m_edit; }
    const QVector<QString> &eventLog() const { return m_eventLog; }

    // 关闭确认钩子：默认弹真对话框；测试/演示注入固定答案，避免 offscreen 下 exec 阻塞
    void setConfirmHook(std::function<bool()> hook) { m_confirm = std::move(hook); }

protected:
    // closeEvent：窗口收到关闭请求时最后过目的一关；ignore() = 拦下不关
    void closeEvent(QCloseEvent *e) override {
        m_eventLog << "Close";
        if (m_dirty && m_confirm && !m_confirm()) {
            e->ignore();
            return;
        }
        e->accept();
    }

    // eventFilter：obj 的一切事件先到这里；返回 true = 吃掉事件，不再传播
    bool eventFilter(QObject *obj, QEvent *ev) override {
        if (obj == m_edit) {
            if (ev->type() == QEvent::KeyPress) {
                auto *ke = static_cast<QKeyEvent *>(ev);
                m_eventLog << QString("KeyPress:%1").arg(ke->key());
                if (ke->key() == Qt::Key_Tab) {
                    m_edit->insertPlainText("    ");  // 拦截 Tab：改插四空格
                    return true;                      // 不再交给默认处理（移交焦点）
                }
            } else if (ev->type() == QEvent::MouseButtonPress) {
                m_eventLog << "MousePress";
            }
        }
        return QWidget::eventFilter(obj, ev);
    }

private:
    QTextEdit *m_edit;
    bool m_dirty = false;
    QVector<QString> m_eventLog;
    std::function<bool()> m_confirm = [this] {
        return QMessageBox::question(this, "未保存", "有未保存修改，确定关闭？")
               == QMessageBox::Yes;
    };
};
