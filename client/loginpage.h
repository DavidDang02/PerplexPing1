// VIEW: the login page (a page inside MainWindow). Collects a username and
// password and announces the Log In and Create Account clicks as signals.
// Does not check credentials itself. Two modes, switched by the link under
// the button:
//
//        Log In                               Create Account
//   +-----------------------------+    +-----------------------------+
//   |         PerplexPing         |    |         PerplexPing         |
//   |  Username [               ] |    |  Username [               ] |
//   |  Password [               ] |    |  Password [               ] |
//   |  (red error box if failed)  |    |  School email [           ] |
//   |  [         Log In         ] |    |  [     Create Account     ] |
//   |  New here? Create an account|    |  Have an account? Log in    |
//   +-----------------------------+    +-----------------------------+
//
// The form is a card about 400 px wide in the middle of the page. A round
// "?" at the bottom left opens a box about the app (✕ or Esc closes it).

#pragma once

#include <QWidget>
#include <QString>

#include "error.h"

class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;

class LoginPage : public QWidget {
  Q_OBJECT

 public:
  explicit LoginPage(QWidget* parent = nullptr);

  QString username() const;
  QString password() const;
  QString email() const;  // only used by Create Account
  void clearFields();  // empties the fields and hides the error, e.g. after logging out

  // Log In (false) or Create Account (true). Switching keeps what's typed
  // and hides the error.
  void setCreateMode(bool create);
  bool isCreateMode() const;

  // Shows the red error box with the sentence for `error`
  // (ViewText::getErrorText), e.g. "Wrong username or password."
  void showError(Error error);
  void clearError();  // hides the red error box

 protected:
  void resizeEvent(QResizeEvent* event) override;

 signals:
  void loginClicked();
  void registerClicked();  // "Create Account"

 private:
  QLabel* titleLabel;
  QLabel* subtitleLabel;  // "Log in" / "Create an account"
  QLineEdit* usernameEdit;
  QLineEdit* passwordEdit;
  QLabel* emailLabel;
  QLineEdit* emailEdit;
  QLabel* errorLabel;
  QPushButton* loginButton;     // shown in Log In mode
  QPushButton* registerButton;  // shown in Create Account mode
  QPushButton* switchButton;    // the link to the other mode
  QToolButton* helpButton;      // the "?" at the bottom left
  QFrame* aboutBox;             // what the app is for, over the page
  bool createMode = false;

  void setAboutVisible(bool visible);
  void placeAboutBox();  // centred, at most kAboutWidth wide, inside the page
  static constexpr int kAboutWidth = 680;
};
