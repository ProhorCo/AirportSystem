#include <QShortcut>
#include <QKeySequence>
#include <QHeaderView>
#include <QMessageBox>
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

	for (auto* table : { ui.tableFlights, ui.tableManifest, ui.tableBaggage }) {
		table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
		table->horizontalHeader()->setStretchLastSection(false);
		table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
		table->setWordWrap(false);
		table->verticalHeader()->setVisible(false);
	}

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
	connect(ui.searchEdit, &QLineEdit::textChanged, this, &GateWindow::loadRightTable);
	connect(ui.clearSearchButton, &QPushButton::clicked, ui.searchEdit, &QLineEdit::clear);

	connect(ui.flightActionButton, &QPushButton::clicked, this, &GateWindow::onFlightActionClicked);
	connect(ui.boardPassengerButton, &QPushButton::clicked, this, &GateWindow::onBoardPassengerClicked);
	connect(ui.cancelBoardingButton, &QPushButton::clicked, this, &GateWindow::onCancelBoardingClicked);
	connect(ui.claimBaggageButton, &QPushButton::clicked, this, &GateWindow::onClaimBaggageClicked);
	connect(ui.lostBaggageButton, &QPushButton::clicked, this, &GateWindow::onLostBaggageClicked);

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
	ui.labelFlightStats->setText("Статистика: —");
	ui.labelFlightInfo->setText("Выберите рейс из списка слева");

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
		ui.tableFlights->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
	}
	else { qDebug() << "SQL error:" << query.lastError().text(); }
}

void GateWindow::selectFlightById(const int instanceId) {
	if (instanceId == -1) return;

	for (int r = 0; r < m_flightsModel->rowCount(); r++) {
		if (m_flightsModel->index(r, 0).data().toInt() == instanceId) {
			ui.tableFlights->selectionModel()->blockSignals(true);
			ui.tableFlights->selectRow(r);
			ui.tableFlights->selectionModel()->blockSignals(false);
			break;
		}
	}
}

void GateWindow::onFlightSelected(const QModelIndex& current, const QModelIndex& previous) {
	if (!current.isValid()) {
		m_currentInstaceId = -1;
		ui.rightPanel->setEnabled(false);
		return;
	}

	int row = current.row();
	int instanceId = m_flightsModel->index(row, 0).data().toInt();
	QString direction = m_flightsModel->index(row, 1).data().toString();
	QString flightNum = m_flightsModel->index(row, 2).data().toString();
	QString route = m_flightsModel->index(row, 3).data().toString();
	QString depIata = m_flightsModel->index(row, 7).data().toString();
	QString status = m_flightsModel->index(row, 8).data().toString();
	bool isDeparture = (depIata == m_baseAirport);
	
	if (isDeparture && (status == "scheduled" || status == "check_in")) {
		auto reply = QMessageBox::question(this, "Открытие посадки",
			QString("Посадка на рейс %1 (%2) ещё не открыта.\nОткрыть посадку сейчас?").arg(flightNum, route));
		if (reply != QMessageBox::Yes) {
			ui.rightPanel->setEnabled(false);
			return;
		}
		QSqlQuery q(DBManager::instance().database());
		q.prepare("UPDATE flights_instances SET status = 'boarding' WHERE id = :id");
		q.bindValue(":id", instanceId);
		if (q.exec()) {
			status = "boarding";

			loadFlights();
			selectFlightById(instanceId);
		}
	}

	if (!isDeparture && (status == "scheduled" || status == "departed" || status == "delayed")) {
		auto reply = QMessageBox::question(this, "Прибытие рейса",
			QString("Рейс %1 (%2) прибыл к гейту?\nЗафиксировать время прибытия и выгрузку багажа?").arg(flightNum, route));
		if (reply != QMessageBox::Yes) {
			ui.rightPanel->setEnabled(false);
			return;
		}
		QSqlDatabase db = DBManager::instance().database();
		db.transaction();
		QSqlQuery q1(db);
		q1.prepare("UPDATE flights_instances SET status = 'arrived', actual_arr_time = NOW() WHERE id = :id");
		q1.bindValue(":id", instanceId);

		QSqlQuery q2(db);
		q2.prepare("UPDATE baggage b JOIN tickets t ON b.ticket_id = t.id "
			"SET b.status = 'unloaded' WHERE t.flight_instance_id = :id AND b.status = 'loaded'");
		q2.bindValue(":id", instanceId);

		if (q1.exec() && q2.exec()) {
			db.commit();
			status = "arrived";

			loadFlights();
			selectFlightById(instanceId);
		}
		else {
			db.rollback();
		}
	}

	if (isDeparture) {
		ui.stackedWorkArea->setCurrentWidget(ui.pageDeparture);
		ui.flightActionButton->setText("Завершить посадку");
		ui.flightActionButton->setEnabled(true);
	}
	else {
		ui.stackedWorkArea->setCurrentWidget(ui.pageArrival);
		ui.flightActionButton->setText("Зафиксировать прибытие");
		ui.flightActionButton->setEnabled(status != "arrived");
	}

	m_currentInstaceId = instanceId;
	m_isDeparture = isDeparture;
	m_currentFlightTitle = QString("Рейс %1 | %2: %3").arg(flightNum, direction, route);
	ui.labelFlightInfo->setText(m_currentFlightTitle);

	ui.searchEdit->blockSignals(true);
	ui.searchEdit->clear();
	ui.searchEdit->blockSignals(false);

	ui.rightPanel->setEnabled(true);
	loadRightTable();
}

void GateWindow::loadRightTable() {
	if (m_currentInstaceId == -1) return;

	QString filter = "%" + ui.searchEdit->text().trimmed() + "%";
	QSqlDatabase db = DBManager::instance().database();

	if (m_isDeparture) {
		QSqlQuery query(db);
		query.prepare(R"(
						SELECT ticket_id,
							COALESCE(seat_no, '—') AS 'Место',
							CONCAT(last_name, ' ', first_name) AS 'Пассажир',
							passport_number AS 'Паспорт',
							ticket_number AS 'Билет',
							CASE ticket_status
								WHEN 'paid' THEN 'Оплачен'
								WHEN 'booked' THEN 'Бронь'
									ELSE ticket_status END AS 'Оплата',
							CASE WHEN has_boarded = 1 THEN 'На борту'
								WHEN seat_no IS NOT NULL THEN 'Зарегистрирован'
									ELSE 'Не зарегистрирован' END AS 'Статус посадки',
							boarding_datetime AS 'Время посадки',
							baggage_pieces AS 'Багаж (мест)',
							ticket_status,
							seat_no,
							has_boarded
						FROM v_passenger_manifest
							WHERE flight_instance_id = :id
								AND (
									last_name LIKE :q1 
									OR first_name LIKE :q2 
									OR passport_number LIKE :q3 
									OR ticket_number LIKE :q4
									)
							ORDER BY (seat_no IS NULL) ASC, has_boarded ASC, seat_no ASC
					)");
		query.bindValue(":id", m_currentInstaceId);
		query.bindValue(":q1", filter);
		query.bindValue(":q2", filter);
		query.bindValue(":q3", filter);
		query.bindValue(":q4", filter);

		if (query.exec()) {
			m_manifestModel->setQuery(std::move(query));
			ui.tableManifest->hideColumn(0);  
			ui.tableManifest->hideColumn(9);  
			ui.tableManifest->hideColumn(10); 
			ui.tableManifest->hideColumn(11);
			ui.tableManifest->resizeColumnsToContents();
			ui.tableManifest->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
		}

		QSqlQuery statQ(db);
		statQ.prepare("SELECT COUNT(seat_no), COALESCE(SUM(has_boarded), 0) "
			"FROM v_passenger_manifest WHERE flight_instance_id = :id");
		statQ.bindValue(":id", m_currentInstaceId);
		if (statQ.exec() && statQ.next()) {
			int registered = statQ.value(0).toInt();
			int boarded = statQ.value(1).toInt();
			ui.labelFlightStats->setText(QString("На борту: %1 / %2 чел.").arg(boarded).arg(registered));
		}
	}
	else {
		QSqlQuery query(db);
		query.prepare(R"(
						SELECT b.id AS baggage_id,
							b.baggage_tag AS 'Бирка',
							CONCAT(p.last_name, ' ', p.first_name) AS 'Пассажир',
							p.passport_number AS 'Паспорт',
							t.ticket_number AS 'Билет',
							b.weight_kg AS 'Вес (кг)',
							CASE b.status
								WHEN 'unloaded' THEN 'Ожидает выдачи'
								WHEN 'claimed'  THEN 'Выдан'
								WHEN 'lost'     THEN 'Утерян'
								WHEN 'loaded'   THEN 'В самолёте'
									ELSE b.status END AS 'Статус багажа',
							b.status
						FROM baggage b
							JOIN tickets t ON b.ticket_id = t.id
							JOIN passengers p ON t.passenger_id = p.id
						WHERE t.flight_instance_id = :id
						AND (
							b.baggage_tag LIKE :q1 
							OR p.last_name LIKE :q2 
							OR p.passport_number LIKE :q3 
							OR t.ticket_number LIKE :q4)
						ORDER BY (b.status = 'unloaded') DESC, p.last_name ASC
					)");
		query.bindValue(":id", m_currentInstaceId);
		query.bindValue(":q1", filter);
		query.bindValue(":q2", filter);
		query.bindValue(":q3", filter);
		query.bindValue(":q4", filter);

		if (query.exec()) {
			m_baggageModel->setQuery(std::move(query));
			ui.tableBaggage->hideColumn(0);
			ui.tableBaggage->hideColumn(7);
			ui.tableBaggage->resizeColumnsToContents();
			ui.tableBaggage->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
		}

		QSqlQuery statQ(db);
		statQ.prepare("SELECT COUNT(b.id), COALESCE(SUM(b.status = 'claimed'), 0) "
			"FROM baggage b JOIN tickets t ON b.ticket_id = t.id "
			"WHERE t.flight_instance_id = :id");
		statQ.bindValue(":id", m_currentInstaceId);
		if (statQ.exec() && statQ.next()) {
			int total = statQ.value(0).toInt();
			int claimed = statQ.value(1).toInt();
			ui.labelFlightStats->setText(QString("Багаж выдан: %1 / %2 мест").arg(claimed).arg(total));
		}
	}
}

void GateWindow::onFlightActionClicked() {
	if (!m_isDeparture || m_currentInstaceId == -1) return;

	QSqlDatabase db = DBManager::instance().database();

	QSqlQuery checkQ(db);
	checkQ.prepare("SELECT COUNT(*) FROM v_passenger_manifest "
		"WHERE flight_instance_id = :id AND seat_no IS NOT NULL AND has_boarded = 0");
	checkQ.bindValue(":id", m_currentInstaceId);

	int notBoarded = 0;
	if (checkQ.exec() && checkQ.next()) {
		notBoarded = checkQ.value(0).toInt();
	}

	QString msg = "Завершить посадку и отправить рейс?";
	if (notBoarded > 0) {
		msg = QString("На посадку не явились %1 зарегистрированных пассажиров.\n"
			"Всё равно закрыть посадку и отправить рейс?").arg(notBoarded);
	}

	if (QMessageBox::question(this, "Завершение посадки", msg) != QMessageBox::Yes) {
		return;
	}

	QSqlQuery updateQ(db);
	updateQ.prepare("UPDATE flights_instances SET status = 'departed', actual_dep_time = NOW() WHERE id = :id");
	updateQ.bindValue(":id", m_currentInstaceId);

	if (updateQ.exec()) {
		statusBar()->showMessage("Посадка завершена, борт отправлен.", 5000);
		loadFlights();
	}
	else {
		QMessageBox::critical(this, "Ошибка БД", updateQ.lastError().text());
	}
}

void GateWindow::onBoardPassengerClicked() {
	QModelIndex idx = ui.tableManifest->currentIndex();
	if (!idx.isValid()) {
		QMessageBox::warning(this, "Внимание", "Выберите пассажира в списке.");
		return;
	}

	int row = idx.row();
	int ticketId = m_manifestModel->index(row, 0).data().toInt();
	QString fullName = m_manifestModel->index(row, 2).data().toString();
	QString ticketStatus = m_manifestModel->index(row, 9).data().toString();
	QVariant seatNo = m_manifestModel->index(row, 10).data();
	int hasBoarded = m_manifestModel->index(row, 11).data().toInt();

	if (ticketStatus != "paid") {
		QMessageBox::warning(this, "Посадка запрещена", "Билет пассажира не оплачен.");
		return;
	}
	if (seatNo.isNull() || seatNo.toString().isEmpty()) {
		QMessageBox::warning(this, "Посадка запрещена", "Пассажир не прошёл регистрацию на рейс.");
		return;
	}
	if (hasBoarded == 1) {
		QMessageBox::information(this, "Информация", "Пассажир уже прошёл на борт.");
		return;
	}

	QSqlDatabase db = DBManager::instance().database();
	db.transaction();

	QSqlQuery q1(db);
	q1.prepare("UPDATE boarding_passes SET has_boarded = 1 WHERE ticket_id = :id");
	q1.bindValue(":id", ticketId);

	QSqlQuery q2(db);
	q2.prepare("UPDATE baggage SET status = 'loaded' WHERE ticket_id = :id AND status = 'checked_in'");
	q2.bindValue(":id", ticketId);

	if (q1.exec() && q2.exec()) {
		db.commit();
		statusBar()->showMessage("Пассажир прошёл на борт: " + fullName, 4000);
		loadRightTable();
	}
	else {
		db.rollback();
		QMessageBox::critical(this, "Ошибка БД", q1.lastError().text() + "\n" + q2.lastError().text());
	}
}

void GateWindow::onCancelBoardingClicked() {
	QModelIndex idx = ui.tableManifest->currentIndex();
	if (!idx.isValid()) {
		QMessageBox::warning(this, "Внимание", "Выберите пассажира в списке.");
		return;
	}

	int row = idx.row();
	int ticketId = m_manifestModel->index(row, 0).data().toInt();
	QString fullName = m_manifestModel->index(row, 2).data().toString();
	int hasBoarded = m_manifestModel->index(row, 11).data().toInt();

	if (hasBoarded == 0) {
		QMessageBox::information(this, "Информация", "Этот пассажир ещё не отмечен как прошедший на борт.");
		return;
	}

	if (QMessageBox::question(this, "Отмена посадки",
		QString("Снять пассажира %1 с посадки?").arg(fullName)) != QMessageBox::Yes) {
		return;
	}

	QSqlDatabase db = DBManager::instance().database();
	db.transaction();

	QSqlQuery q1(db);
	q1.prepare("UPDATE boarding_passes SET has_boarded = 0, boarding_datetime = NULL WHERE ticket_id = :id");
	q1.bindValue(":id", ticketId);

	QSqlQuery q2(db);
	q2.prepare("UPDATE baggage SET status = 'checked_in' WHERE ticket_id = :id AND status = 'loaded'");
	q2.bindValue(":id", ticketId);

	if (q1.exec() && q2.exec()) {
		db.commit();
		statusBar()->showMessage("Посадка отменена: " + fullName, 4000);
		loadRightTable();
	}
	else {
		db.rollback();
		QMessageBox::critical(this, "Ошибка БД", q1.lastError().text());
	}
}

void GateWindow::onClaimBaggageClicked() {
	QModelIndex idx = ui.tableBaggage->currentIndex();
	if (!idx.isValid()) {
		QMessageBox::warning(this, "Внимание", "Выберите место багажа в списке.");
		return;
	}

	int row = idx.row();
	int baggageId = m_baggageModel->index(row, 0).data().toInt();
	QString tag = m_baggageModel->index(row, 1).data().toString();
	QString status = m_baggageModel->index(row, 7).data().toString();

	if (status != "unloaded") {
		QMessageBox::information(this, "Информация", "Этот багаж уже выдан или ещё не выгружен из самолёта.");
		return;
	}

	QSqlQuery query(DBManager::instance().database());
	query.prepare("UPDATE baggage SET status = 'claimed' WHERE id = :id");
	query.bindValue(":id", baggageId);

	if (query.exec()) {
		statusBar()->showMessage("Багаж выдан по бирке: " + tag, 4000);
		loadRightTable();
	}
	else {
		QMessageBox::critical(this, "Ошибка БД", query.lastError().text());
	}
}

void GateWindow::onLostBaggageClicked() {
	QModelIndex idx = ui.tableBaggage->currentIndex();
	if (!idx.isValid()) {
		QMessageBox::warning(this, "Внимание", "Выберите место багажа в списке.");
		return;
	}

	int row = idx.row();
	int baggageId = m_baggageModel->index(row, 0).data().toInt();
	QString tag = m_baggageModel->index(row, 1).data().toString();
	QString status = m_baggageModel->index(row, 7).data().toString();

	if (status != "unloaded") {
		QMessageBox::information(this, "Информация", "Отметить утерянным можно только невыданный багаж.");
		return;
	}

	if (QMessageBox::question(this, "Розыск багажа",
		QString("Оформить багаж с биркой %1 как утерянный?").arg(tag)) != QMessageBox::Yes) {
		return;
	}

	QSqlQuery query(DBManager::instance().database());
	query.prepare("UPDATE baggage SET status = 'lost' WHERE id = :id");
	query.bindValue(":id", baggageId);

	if (query.exec()) {
		statusBar()->showMessage("Багаж отмечен как утерянный: " + tag, 4000);
		loadRightTable();
	}
	else {
		QMessageBox::critical(this, "Ошибка БД", query.lastError().text());
	}
}
