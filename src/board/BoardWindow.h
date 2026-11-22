#pragma once

#include <QWidget>
#include <QTimer>
#include <QColor>
#include <QString>
#include "ui_BoardWindow.h"
#include "common/Session.h"

enum class BoardMode { 
	Departures, 
	Arrivals
};

struct StatusStyle { 
	QString text; 
	QColor bgColor; 
	QColor textColor; 
};

class BoardWindow : public QWidget {
	Q_OBJECT

public:
	explicit BoardWindow(const UserSession& session, QWidget *parent = nullptr);
	~BoardWindow();

signals:
	void logoutRequested();

private:
	Ui::BoardWindowClass ui;

	void switchMode(BoardMode newMode);
	void loadBoardData();
	void updateClock();

	int parseUtcOffsetSeconds(const QString& tzStr) const;
	StatusStyle getStatusStyle(const QString& rawStatus) const;

	UserSession m_session;
	QString m_baseAirport;
	BoardMode m_currentMode = BoardMode::Departures;

	QTimer* m_switchTimer = nullptr;
	QTimer* m_clockTimer = nullptr;
};

