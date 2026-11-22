#pragma once

#include <QWidget>
#include "ui_BoardWindow.h"
#include "common/Session.h"

class BoardWindow : public QWidget {
	Q_OBJECT

public:
	explicit BoardWindow(const UserSession& session, QWidget *parent = nullptr);
	~BoardWindow();

signals:
	void logoutRequested();

private:
	Ui::BoardWindowClass ui;

	UserSession m_session;
};

