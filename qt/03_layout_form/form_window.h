#pragma once
// 03 · 联系人表单：四种布局之一 QFormLayout + 常用控件 + 信号驱动状态联动
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSlider>
#include <QSpinBox>
#include <QTextEdit>
#include <QWidget>

class FormWindow : public QWidget {
    Q_OBJECT
public:
    explicit FormWindow(QWidget *parent = nullptr) : QWidget(parent) {
        auto *lay = new QFormLayout(this);  // 标签-字段两列：表单场景的专用布局
        m_name = new QLineEdit(this);
        m_age = new QSpinBox(this);
        m_age->setRange(1, 120);
        m_slider = new QSlider(Qt::Horizontal, this);
        m_slider->setRange(1, 120);
        m_email = new QLineEdit(this);
        // 邮箱校验器：validator 决定输入框的 Invalid/Intermediate/Acceptable 三态
        m_email->setValidator(new QRegularExpressionValidator(
            QRegularExpression("[\\w.+-]+@[\\w-]+\\.[\\w.-]+"), this));
        m_notes = new QTextEdit(this);
        m_submit = new QPushButton("提交", this);
        lay->addRow("姓名*", m_name);
        lay->addRow("年龄", m_age);
        lay->addRow("年龄滑条", m_slider);
        lay->addRow("邮箱*", m_email);
        lay->addRow("备注", m_notes);
        lay->addRow(m_submit);

        // 双向联动：spin 与 slider 互为镜像
        connect(m_age, &QSpinBox::valueChanged, m_slider, &QSlider::setValue);
        connect(m_slider, &QSlider::valueChanged, m_age, &QSpinBox::setValue);
        // 必填校验驱动提交按钮：任一必填输入变化就重算 enabled 状态
        connect(m_name, &QLineEdit::textChanged, this, &FormWindow::updateSubmit);
        connect(m_email, &QLineEdit::textChanged, this, &FormWindow::updateSubmit);
        updateSubmit();
    }

    QLineEdit *nameEdit() const { return m_name; }
    QLineEdit *emailEdit() const { return m_email; }
    QPushButton *submitButton() const { return m_submit; }
    QSpinBox *ageBox() const { return m_age; }
    QSlider *ageSlider() const { return m_slider; }

private slots:
    void updateSubmit() {
        // 必填 = 姓名、邮箱非空；邮箱格式另由 validator 把关（状态不影响 enabled，见测试口径）
        bool filled = !m_name->text().isEmpty() && !m_email->text().isEmpty();
        m_submit->setEnabled(filled);
    }

private:
    QLineEdit *m_name;
    QSpinBox *m_age;
    QSlider *m_slider;
    QLineEdit *m_email;
    QTextEdit *m_notes;
    QPushButton *m_submit;
};
