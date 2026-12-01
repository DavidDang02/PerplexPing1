#include "loginpage.h"

#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "viewtext.h"
#include "uifonts.h"

LoginPage::LoginPage(QWidget* parent) : QWidget(parent) {
  // A card in the middle of the page: stretch | card | stretch, both ways.
  auto* outerLayout = new QVBoxLayout(this);
  auto* row = new QHBoxLayout;
  auto* card = new QFrame(this);
  card->setObjectName("LoginCard");
  card->setFixedWidth(440);  // ~400 px of form inside the padding
  card->setStyleSheet(
      "#LoginCard { background-color: palette(base); border: 1px solid palette(mid);"
      " border-radius: 12px; }");
  outerLayout->addStretch();
  row->addStretch();
  row->addWidget(card);
  row->addStretch();
  outerLayout->addLayout(row);
  outerLayout->addStretch();

  auto* mainLayout = new QVBoxLayout(card);
  mainLayout->setContentsMargins(20, 24, 20, 20);
  mainLayout->setSpacing(10);

  titleLabel = new QLabel("PerplexPing", card);
  titleLabel->setAlignment(Qt::AlignCenter);
  QFont titleFont = titleLabel->font();
  titleFont.setPointSize(UiFont::kBrand);
  titleFont.setBold(true);
  titleLabel->setFont(titleFont);
  mainLayout->addWidget(titleLabel);
  subtitleLabel = new QLabel(card);
  subtitleLabel->setAlignment(Qt::AlignCenter);
  subtitleLabel->setStyleSheet("color: palette(placeholder-text);");
  mainLayout->addWidget(subtitleLabel);
  mainLayout->addSpacing(6);

  auto* formLayout = new QFormLayout;
  formLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  formLayout->setRowWrapPolicy(QFormLayout::WrapAllRows);  // labels above the boxes: fits 400 px
  usernameEdit = new QLineEdit(card);
  usernameEdit->setPlaceholderText("Username");
  passwordEdit = new QLineEdit(card);
  passwordEdit->setEchoMode(QLineEdit::Password);
  passwordEdit->setPlaceholderText("Password");
  emailLabel = new QLabel("School email", card);
  emailEdit = new QLineEdit(card);
  emailEdit->setPlaceholderText("you@scu.edu");
  formLayout->addRow("Username", usernameEdit);
  formLayout->addRow("Password", passwordEdit);
  formLayout->addRow(emailLabel, emailEdit);
  mainLayout->addLayout(formLayout);

  errorLabel = new QLabel(card);
  UiStyle::setErrorBox(errorLabel);
  errorLabel->setAlignment(Qt::AlignCenter);
  errorLabel->setWordWrap(true);
  errorLabel->hide();
  mainLayout->addWidget(errorLabel);

  loginButton = new QPushButton("Log In", card);
  loginButton->setStyleSheet(UiStyle::kPrimaryButton);
  loginButton->setCursor(Qt::PointingHandCursor);
  registerButton = new QPushButton("Create Account", card);
  registerButton->setStyleSheet(UiStyle::kPrimaryButton);
  registerButton->setCursor(Qt::PointingHandCursor);
  mainLayout->addWidget(loginButton);
  mainLayout->addWidget(registerButton);

  switchButton = new QPushButton(card);
  switchButton->setStyleSheet(UiStyle::kLinkButton);
  switchButton->setCursor(Qt::PointingHandCursor);
  switchButton->setFocusPolicy(Qt::TabFocus);
  mainLayout->addWidget(switchButton, 0, Qt::AlignHCenter);

  connect(loginButton, &QPushButton::clicked, this, &LoginPage::loginClicked);
  connect(registerButton, &QPushButton::clicked, this, &LoginPage::registerClicked);
  connect(switchButton, &QPushButton::clicked, this, [this] { setCreateMode(!createMode); });
  // Enter in the last box presses the mode's button.
  connect(passwordEdit, &QLineEdit::returnPressed, this, [this] {
    if (createMode) {
      emailEdit->setFocus();
    } else {
      emit loginClicked();
    }
  });
  connect(emailEdit, &QLineEdit::returnPressed, this, &LoginPage::registerClicked);

  setCreateMode(false);
}

void LoginPage::setCreateMode(bool create) {
  createMode = create;
  subtitleLabel->setText(create ? "Create an account" : "Log in");
  emailLabel->setVisible(create);
  emailEdit->setVisible(create);
  loginButton->setVisible(!create);
  registerButton->setVisible(create);
  loginButton->setDefault(!create);
  registerButton->setDefault(create);
  switchButton->setText(create ? "Have an account? Log in" : "New here? Create an account");
  clearError();
}

bool LoginPage::isCreateMode() const {
  return createMode;
}

QString LoginPage::username() const {
  return usernameEdit->text();
}

QString LoginPage::password() const {
  return passwordEdit->text();
}

QString LoginPage::email() const {
  return emailEdit->text();
}

void LoginPage::clearFields() {
  usernameEdit->clear();
  passwordEdit->clear();
  emailEdit->clear();
  setCreateMode(false);  // back to Log In, e.g. after logging out
  usernameEdit->setFocus();
}

void LoginPage::showError(Error error) {
  errorLabel->setText(ViewText::getErrorText(error));
  errorLabel->show();
}

void LoginPage::clearError() {
  errorLabel->clear();
  errorLabel->hide();
}
