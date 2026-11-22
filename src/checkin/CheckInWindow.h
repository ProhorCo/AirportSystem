#pragma once

#include <QMainWindow>
#include "ui_CheckInWindow.h"
#include "common/Session.h"

class CheckInWindow : public QMainWindow {
	Q_OBJECT

public:
	CheckInWindow(const UserSession& session, QWidget *parent = nullptr);
	~CheckInWindow();

signals:
	void logoutRequested();

private:
	Ui::CheckInWindowClass ui;

	UserSession m_session;
};

