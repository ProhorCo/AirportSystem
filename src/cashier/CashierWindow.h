#pragma once

#include <QMainWindow>
#include "ui_CashierWindow.h"
#include "common/Session.h"

class CashierWindow : public QMainWindow {
	Q_OBJECT

public:
	CashierWindow(const UserSession& session, QWidget *parent = nullptr);
	~CashierWindow();

signals:
	void logoutRequested();

private:
	Ui::CashierWindowClass ui;

	UserSession m_session;
};

