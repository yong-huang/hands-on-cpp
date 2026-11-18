#pragma once
// 05 · 自定义查找对话框：QDialog 子类 + accept/reject 两条路径 + 数据回传信号
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

class FindDialog : public QDialog {
    Q_OBJECT
public:
    explicit FindDialog(QWidget *parent = nullptr) : QDialog(parent) {
        setWindowTitle("查找");
        auto *field = new QLineEdit(this);
        auto *cs = new QCheckBox("区分大小写", this);
        auto *box = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        box->button(QDialogButtonBox::Ok)->setText("查找");
        auto *lay = new QVBoxLayout(this);
        lay->addWidget(field);
        lay->addWidget(cs);
        lay->addWidget(box);

        connect(box, &QDialogButtonBox::accepted, this, [this, field, cs] {
            emit findRequested(field->text(), cs->isChecked());
            accept();  // 关闭并把 result 置为 Accepted
        });
        connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);

        m_field = field;
        m_cs = cs;
        m_ok = box->button(QDialogButtonBox::Ok);
        m_cancel = box->button(QDialogButtonBox::Cancel);
    }

    QLineEdit *field() const { return m_field; }
    QPushButton *okButton() const { return m_ok; }
    QPushButton *cancelButton() const { return m_cancel; }

signals:
    // 数据回传的正确姿势：发信号而不是让父窗口扒内部控件
    void findRequested(const QString &text, bool caseSensitive);
private:
    QLineEdit *m_field;
    QCheckBox *m_cs;
    QPushButton *m_ok;
    QPushButton *m_cancel;
};
