// VIEW: the "Are you sure?" box shown before anything destructive.

#pragma once

#include <QString>
#include <QWidget>

class QMessageBox;
class QPushButton;

// Asks before a destructive action: a box with the warning icon, `title` as
// its bold first line (and window title), the explanation `text` under it, a Cancel button (the default, and what Esc does) and a
// red button named after the action ("Delete Session", "End Session", ...).
// Returns true only when the user clicks the action button.
//
// `destructive` false gives the action button the blue primary style
// instead (for one-way but not harmful actions such as Publish).
bool confirmDestructive(QWidget* parent, const QString& title, const QString& text,
                        const QString& actionLabel, bool destructive = true);

// Builds the box confirmDestructive() shows, without showing it (the tests
// check its buttons). `actionButton` gets the action button. The caller
// owns the box.
QMessageBox* makeConfirmBox(QWidget* parent, const QString& title, const QString& text,
                            const QString& actionLabel, bool destructive,
                            QPushButton** actionButton);
