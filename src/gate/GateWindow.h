#pragma once

#include <QMainWindow>
#include "ui_GateWindow.h"
#include "common/Session.h"

class GateWindow : public QMainWindow {
	Q_OBJECT

public:
	GateWindow(const UserSession& session, QWidget *parent = nullptr);
	~GateWindow();

signals:
	void logoutRequested();

private:
	Ui::GateWindowClass ui;

	UserSession m_session;
};

