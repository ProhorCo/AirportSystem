#pragma once

#include <QDialog>
#include "ui_LoginWindow.h"
#include "common/Session.h"

class LoginWindow : public QDialog {
	Q_OBJECT

public:
	LoginWindow(QWidget *parent = nullptr);
	~LoginWindow();

	UserSession getSession() { return m_session; }

private slots:
	void on_loginButton_clicked();

private:
	Ui::LoginWindowClass ui;

	UserSession m_session;
};

