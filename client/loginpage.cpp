#include "loginpage.h"

#include <algorithm>

#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QToolButton>
#include <QVBoxLayout>

#include "icons.h"
#include "viewtext.h"
#include "uifonts.h"

namespace {
// The "?" box: what PerplexPing is and how it is used.
const char* const kAboutText =
    "Welcome to PerplexPing! To log in, please create an account (requires an SCU email). "
    "You can then create or join classrooms, and begin creating or joining a live session.\n\n"
    "The intention of this app is to be used in classrooms. An educator, at the beginning of a "
    "class or lecture, can start a live session, and their students can then join the live "
    "session. Throughout the live session, if a student feels confused or has a question (but "
    "maybe doesn't want to say it out loud, or doesn't want to interrupt their teacher), they "
    "can submit it, and it will be recorded for the educator to see later.\n\n"
    "After a session, the educator can answer any of the questions, or delete inappropriate "
    "ones, as well as add a link to Panopto to connect to a classroom recording. They can then "
    "publish the session, so that the students can see it.\n\n"
    "When looking at a past session, students can answer each others questions, and also see "
    "when the class was confused. By clicking on a timeline, or any of the questions, the "
    "Panopto video will also move to that timestamp, so students can quickly rewatch that "
    "section of the lecture.\n\n"
    "We hope you enjoy using our app!";
}  // namespace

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

  // ---- "?" at the bottom left: opens the About box ----
  helpButton = new QToolButton(this);
  helpButton->setObjectName("HelpButton");
  helpButton->setText("?");
  helpButton->setToolTip("About PerplexPing");
  helpButton->setCursor(Qt::PointingHandCursor);
  helpButton->setFixedSize(40, 40);
  helpButton->setStyleSheet(
      QString("#HelpButton { font-size: %1pt; font-weight: 700; color: palette(text);"
              " background-color: palette(base); border: 1px solid palette(mid);"
              " border-radius: 20px; }"
              "#HelpButton:hover { border-color: palette(highlight); }")
          .arg(UiFont::kHeading));
  outerLayout->addWidget(helpButton, 0, Qt::AlignLeft | Qt::AlignBottom);

  // ---- The About box: floats over the page, not in the layout ----
  aboutBox = new QFrame(this);
  aboutBox->setObjectName("AboutBox");
  aboutBox->setStyleSheet(
      "#AboutBox { background-color: palette(base); border: 1px solid palette(mid);"
      " border-radius: 12px; }");
  auto* aboutLayout = new QVBoxLayout(aboutBox);
  aboutLayout->setContentsMargins(24, 16, 12, 20);
  auto* aboutHeader = new QHBoxLayout;
  auto* aboutTitle = new QLabel("About PerplexPing", aboutBox);
  QFont aboutTitleFont = aboutTitle->font();
  aboutTitleFont.setPointSize(UiFont::kHeading);
  aboutTitleFont.setBold(true);
  aboutTitle->setFont(aboutTitleFont);
  auto* closeAbout = new QToolButton(aboutBox);
  closeAbout->setObjectName("CloseAbout");
  closeAbout->setText("✕");
  closeAbout->setToolTip("Close");
  closeAbout->setCursor(Qt::PointingHandCursor);
  closeAbout->setStyleSheet(
      "#CloseAbout { border: none; background: transparent; padding: 4px 8px; }"
      "#CloseAbout:hover { background: rgba(127, 127, 127, 0.2); border-radius: 4px; }");
  aboutHeader->addWidget(aboutTitle);
  aboutHeader->addStretch();
  aboutHeader->addWidget(closeAbout, 0, Qt::AlignTop);
  aboutLayout->addLayout(aboutHeader);
  // Scrolls if the window is too short for the whole text.
  auto* aboutScroll = new QScrollArea(aboutBox);
  aboutScroll->setObjectName("AboutScroll");
  aboutScroll->setFrameShape(QFrame::NoFrame);
  aboutScroll->setWidgetResizable(true);
  aboutScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  aboutScroll->setStyleSheet("#AboutScroll, #AboutScroll > QWidget > QWidget { background: transparent; }");
  auto* aboutText = new QLabel(kAboutText);
  aboutText->setObjectName("AboutText");
  aboutText->setWordWrap(true);
  aboutText->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  aboutText->setContentsMargins(0, 0, 12, 0);  // room for the scroll bar
  aboutScroll->setWidget(aboutText);
  aboutLayout->addWidget(aboutScroll);
  aboutBox->hide();

  connect(helpButton, &QToolButton::clicked, this, [this] { setAboutVisible(aboutBox->isHidden()); });
  connect(closeAbout, &QToolButton::clicked, this, [this] { setAboutVisible(false); });
  auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
  escape->setContext(Qt::WidgetWithChildrenShortcut);
  connect(escape, &QShortcut::activated, this, [this] { setAboutVisible(false); });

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
  Icons::addRevealButton(passwordEdit);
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

void LoginPage::setAboutVisible(bool visible) {
  aboutBox->setVisible(visible);
  if (visible) {
    placeAboutBox();
    aboutBox->raise();
  }
}

void LoginPage::placeAboutBox() {
  if (aboutBox->isHidden()) {
    return;
  }
  const int width = std::min(kAboutWidth, this->width() - 48);
  // As tall as the text needs, but inside the page (above the "?").
  const auto* text = aboutBox->findChild<QLabel*>("AboutText");
  const QMargins m = aboutBox->layout()->contentsMargins();
  const int textWidth = width - m.left() - m.right() - text->contentsMargins().right();
  const int textHeight = text->fontMetrics()
                             .boundingRect(QRect(0, 0, textWidth, 100000), Qt::TextWordWrap, text->text())
                             .height();
  const int wanted = m.top() + m.bottom() + aboutBox->layout()->spacing() +
                     aboutBox->layout()->itemAt(0)->sizeHint().height() + textHeight + 16;
  const int height = std::min(wanted, this->height() - 48 - helpButton->height());
  aboutBox->setGeometry((this->width() - width) / 2, (this->height() - helpButton->height() - height) / 2,
                        width, height);
}

void LoginPage::resizeEvent(QResizeEvent* event) {
  QWidget::resizeEvent(event);
  placeAboutBox();
}

void LoginPage::clearError() {
  errorLabel->clear();
  errorLabel->hide();
}
