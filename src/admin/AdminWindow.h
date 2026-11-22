#pragma once

#include <QMainWindow>
#include "ui_AdminWindow.h"
#include "common/Session.h"

class AdminWindow : public QMainWindow {
	Q_OBJECT

public:
	explicit AdminWindow(const UserSession& session, QWidget *parent = nullptr);
	~AdminWindow();

signals:
	void logoutRequested();

private:
	Ui::AdminWindowClass ui;

	UserSession m_session;
};

