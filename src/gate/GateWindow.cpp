#include <QShortcut>
#include <QKeySequence>
#include <QHeaderView>
#include <QSqlQuery>
#include <QSqlError>
#include "GateWindow.h"
#include "common/DBManager.h"

GateWindow::GateWindow(const UserSession& session, QWidget *parent)
	: QMainWindow(parent), m_session(session) {
	ui.setupUi(this);

	this->showMaximized();

	setWindowTitle("Гейт — " + m_session.fullName);
	statusBar()->showMessage("Активная смена: " + m_session.fullName + " | БД: Подключено");

	m_baseAirport = DBManager::instance().getBaseAirport();

	m_flightsModel = new QSqlQueryModel(this);
	m_manifestModel = new QSqlQueryModel(this);
	m_baggageModel = new QSqlQueryModel(this);
	ui.tableFlights->setModel(m_flightsModel);
	ui.tableManifest->setModel(m_manifestModel);
	ui.tableBaggage->setModel(m_baggageModel);

	ui.tableFlights->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
	ui.tableManifest->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
	ui.tableBaggage->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

	ui.rightPanel->setEnabled(false);
	ui.splitter->setStretchFactor(0, 35);
	ui.splitter->setStretchFactor(1, 65);

	auto* logoutShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
	connect(logoutShortcut, &QShortcut::activated, this, [this]() {
		emit logoutRequested();
		this->close();
		});

	connect(ui.comboGate, &QComboBox::currentTextChanged, this, &GateWindow::loadFlights);
	connect(ui.updateButton, &QPushButton::clicked, this, &GateWindow::loadFlights);
	connect(ui.tableFlights->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &GateWindow::onFlightSelected);

	GateWindow::loadGates();
}

GateWindow::~GateWindow() {}

void GateWindow::loadGates() {
	ui.comboGate->blockSignals(true);
	ui.comboGate->clear();

	QSqlQuery query(DBManager::instance().database());

	if (query.exec("SELECT DISTINCT gate FROM flights_instances "
		"WHERE gate IS NOT NULL AND gate != '' "
		"ORDER BY gate")) {
		while (query.next()) {
			ui.comboGate->addItem(query.value(0).toString());
		}
	}

	ui.comboGate->blockSignals(false);
	if (ui.comboGate->count() > 0) {
		GateWindow::loadFlights();
	}
}

void GateWindow::loadFlights() {
	m_currentInstaceId = -1;
	ui.rightPanel->setEnabled(false);

	QString gate = ui.comboGate->currentText();
	if (gate.isEmpty()) return;

	QSqlQuery query(DBManager::instance().database());
	query.prepare(R"(
				SELECT instance_id,
						CASE WHEN dep_iata = :base1 THEN 'Вылет' 
							ELSE 'Прилет' END AS 'Направление',
						flight_number AS 'Рейс',
						CASE WHEN dep_iata = :base2 THEN CONCAT(arr_city, ' (', arr_iata, ')')
							ELSE CONCAT(dep_city, ' (', dep_iata, ')') END AS 'Маршрут',
						dep_date AS 'Дата', 
						CASE WHEN dep_iata = :base3 THEN scheduled_dep_time 
							ELSE scheduled_arr_time END AS 'Время',
						CASE status
							WHEN 'scheduled' THEN 'По расписанию'
							WHEN 'check_in'  THEN 'Регистрация'
							WHEN 'boarding'  THEN 'Идёт посадка'
							WHEN 'delayed'   THEN 'Задержан'
							WHEN 'departed'  THEN 'В пути'
							WHEN 'arrived'   THEN 'Прибыл'
							ELSE status END AS 'Статус',
						dep_iata,
						status
				FROM v_airport_board
				WHERE gate = :gate
					AND (
						(dep_iata = :base4 AND status IN ('scheduled', 'check_in', 'boarding', 'delayed'))
						OR
						(arr_iata = :base5 AND status In ('scheduled', 'departed', 'delayed', 'arrived'))
					)
				ORDER BY dep_date ASC, `Время` ASC
	)");

	query.bindValue(":base1", m_baseAirport);
	query.bindValue(":base2", m_baseAirport);
	query.bindValue(":base3", m_baseAirport);
	query.bindValue(":base4", m_baseAirport);
	query.bindValue(":base5", m_baseAirport);
	query.bindValue(":gate", gate);

	if (query.exec()) {
		m_flightsModel->setQuery(std::move(query));
		ui.tableFlights->hideColumn(0);
		ui.tableFlights->hideColumn(7);
		ui.tableFlights->hideColumn(8);
		ui.tableFlights->resizeColumnsToContents();
	}
	else { qDebug() << "SQL error:" << query.lastError().text(); }
}

void GateWindow::onFlightSelected(const QModelIndex& current, const QModelIndex& previous) {
	// TODO 
	// отклик правой панели на выбор рейса в левой
}
