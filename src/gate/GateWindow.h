#pragma once

#include <QMainWindow>
#include <QSqlQueryModel>
#include "ui_GateWindow.h"
#include "common/Session.h"

class GateWindow : public QMainWindow {
	Q_OBJECT

public:
	GateWindow(const UserSession& session, QWidget *parent = nullptr);
	~GateWindow();

signals:
	void logoutRequested();

private slots:
	void loadGates();
	void loadFlights();
	void onFlightSelected(const QModelIndex& current, const QModelIndex& previous);
	void loadRightTable();
	void selectFlightById(const int instanceId);

	void onFlightActionClicked();
	void onBoardPassengerClicked();
	void onCancelBoardingClicked();
	void onClaimBaggageClicked();
	void onLostBaggageClicked();

private:
	Ui::GateWindowClass ui;

	UserSession m_session;
	QString m_baseAirport;

	int m_currentInstaceId = -1;
	bool m_isDeparture = true;
	QString m_currentFlightTitle;

	QSqlQueryModel* m_flightsModel = nullptr;
	QSqlQueryModel* m_manifestModel = nullptr;
	QSqlQueryModel* m_baggageModel = nullptr;

};

