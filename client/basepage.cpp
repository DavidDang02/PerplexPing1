#include "basepage.h"

#include <QFont>
#include <QInputDialog>
#include <QPlainTextEdit>

#include "confirmdialog.h"
#include "viewtext.h"

BasePage::BasePage(AppController* controller, QWidget* parent)
    : QWidget(parent), controller(controller) {}

bool BasePage::showError(const QString& /*request*/, Error /*error*/) {
    return false;
}

void BasePage::clearErrors() {
    for (QLabel* label : errorLabels) {
        clearError(label);
    }
}

QLabel* BasePage::makeErrorLabel() {
    auto* label = new QLabel(this);
    UiStyle::setErrorBox(label);
    label->setWordWrap(true);
    label->hide();
    errorLabels.append(label);
    return label;
}

void BasePage::setError(QLabel* label, Error error) {
    label->setText(ViewText::getErrorText(error));
    label->setVisible(error != Error::None);
}

void BasePage::clearError(QLabel* label) {
    label->clear();
    label->hide();
}

QLabel* BasePage::makeHeading(const QString& text, int pointSize) {
    auto* label = new QLabel(text, this);
    QFont font = label->font();
    font.setPointSize(pointSize);
    font.setBold(true);
    label->setFont(font);
    return label;
}

bool BasePage::confirm(const QString& title, const QString& text, const QString& actionLabel,
                       bool destructive) {
    return confirmDestructive(this, title, text, actionLabel, destructive);
}

void BasePage::setErrorText(QLabel* label, const QString& text) {
    label->setText(text);
    label->show();
}

QString BasePage::askForText(const QString& title, const QString& label, const QString& text,
                             bool* ok) {
    QInputDialog dialog(this);
    dialog.setWindowTitle(title);
    dialog.setLabelText(label);
    dialog.setOption(QInputDialog::UsePlainTextEditForTextInput);
    dialog.setTextValue(text);
    // QInputDialog's text box doesn't wrap: long text ran off to the right.
    if (auto* edit = dialog.findChild<QPlainTextEdit*>()) {
        edit->setLineWrapMode(QPlainTextEdit::WidgetWidth);
        edit->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    }
    dialog.resize(560, 320);  // QInputDialog's own size cut long questions off
    *ok = dialog.exec() == QDialog::Accepted;
    return dialog.textValue();
}
