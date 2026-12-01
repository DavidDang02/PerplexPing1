#include "confirmdialog.h"

#include <QMessageBox>
#include <QPushButton>

#include "uifonts.h"

QMessageBox* makeConfirmBox(QWidget* parent, const QString& title, const QString& text,
                            const QString& actionLabel, bool destructive,
                            QPushButton** actionButton) {
    auto* box = new QMessageBox(parent);
    // macOS draws no title bar text on a message box, so the title is also
    // the box's bold first line, with the explanation under it.
    box->setWindowTitle(title);
    box->setIcon(destructive ? QMessageBox::Warning : QMessageBox::Question);
    box->setText(title);
    box->setInformativeText(text);

    QPushButton* action =
        box->addButton(actionLabel, destructive ? QMessageBox::DestructiveRole
                                                : QMessageBox::AcceptRole);
    QPushButton* cancel = box->addButton("Cancel", QMessageBox::RejectRole);
    action->setStyleSheet(destructive ? UiStyle::kDangerButton : UiStyle::kPrimaryButton);
    cancel->setStyleSheet(UiStyle::kButtons);  // the app's outlined secondary button
    action->setCursor(Qt::PointingHandCursor);
    cancel->setCursor(Qt::PointingHandCursor);
    // Cancel is the safe choice: Return and Esc both pick it.
    action->setAutoDefault(false);
    box->setDefaultButton(cancel);
    box->setEscapeButton(cancel);
    if (actionButton) {
        *actionButton = action;
    }
    return box;
}

bool confirmDestructive(QWidget* parent, const QString& title, const QString& text,
                        const QString& actionLabel, bool destructive) {
    QPushButton* action = nullptr;
    QMessageBox* box = makeConfirmBox(parent, title, text, actionLabel, destructive, &action);
    box->exec();
    const bool confirmed = box->clickedButton() == action;
    delete box;
    return confirmed;
}
