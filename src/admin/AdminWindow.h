 #pragma once

#include <QMainWindow>
#include <QSqlQueryModel>
#include <QSqlQuery>
#include "ui_AdminWindow.h"
#include "common/Session.h"

class AdminWindow : public QMainWindow {
	Q_OBJECT

public:
	explicit AdminWindow(const UserSession& session, QWidget* parent = nullptr);
	~AdminWindow();

signals:
	void logoutRequested();

private slots:
	// tab 1
	void onScheduleRowChanged(const QModelIndex& current, const QModelIndex& previous);
	void onAddInstance();
	void onUpdateInstance();
	void onShowManifest();

	// tab 2
	void onRouteRowChanged(const QModelIndex& current, const QModelIndex& previous);
	void onAddRoute();
	void onUpdateRoute();
	void onDeleteRoute();

	// tab 3
	void onAircraftRowChanged(const QModelIndex& current, const QModelIndex& previous);
	void onAddAircraft();
	void onUpdateAircraft();
	void onDeleteAircraft();

	void onAirportRowChanged(const QModelIndex& current, const QModelIndex& previous);
	void onAddAirport();
	void onUpdateAirport();
	void onDeleteAirport();

	// tab 4
	void onStaffRowChanged(const QModelIndex& current, const QModelIndex& previous);
	void onAddEmployee();
	void onUpdateEmployee();

private:
	Ui::AdminWindowClass ui;
	UserSession m_session;

	QSqlQueryModel* m_scheduleModel = nullptr;
	QSqlQueryModel* m_routesModel = nullptr;
	QSqlQueryModel* m_aircraftsModel = nullptr;
	QSqlQueryModel* m_airportsModel = nullptr;
	QSqlQueryModel* m_staffModel = nullptr;

	int m_selectedInstanceId = -1;
	int m_selectedRouteId = -1;
	int m_selectedAircraftId = -1;
	int m_selectedAirportId = -1;
	int m_selectedEmployeeId = -1;

	void setupTables();
	void setupValidatorsAndDefaults();
	void refreshAllData();
	void refreshSchedule();
	void refreshRoutes();
	void refreshAircrafts();
	void refreshAirports();
	void refreshStaff();
	void refreshComboBoxes();

	void showDbError(const QSqlQuery& query, const QString& title = "Ошибка базы данных");
	QString hashPassword(const QString& plainPassword) const;
};