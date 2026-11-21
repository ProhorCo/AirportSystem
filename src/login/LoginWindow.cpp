#include "LoginWindow.h"
#include "common/DBManager.h"

LoginWindow::LoginWindow(QWidget *parent)
	: QDialog(parent) {
	ui.setupUi(this);
	ui.errorLabel->setText("");
}

LoginWindow::~LoginWindow() {}

void LoginWindow::on_loginButton_clicked() {
	QString userLogin = ui.loginEdit->text().trimmed();
	QString userPassword = ui.passwordEdit->text();

	if (userLogin.isEmpty() || userPassword.isEmpty()) {
		ui.errorLabel->setText("Введите логин и пароль!");
		return;
	}

	UserSession session = DBManager::instance().authenticate(userLogin, userPassword);
	if (session.isValid()) {
		m_session = session;
		accept(); 
	}
	else {
		ui.errorLabel->setText(DBManager::instance().lastError());
	}
}

