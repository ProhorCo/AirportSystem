#include "AdminWindow.h"
#include "common/DBManager.h"

#include <QShortcut>
#include <QKeySequence>
#include <QMessageBox>
#include <QSqlError>
#include <QRegularExpressionValidator>
#include <QCryptographicHash>
#include <QHeaderView>
#include <QDialog>
#include <QVBoxLayout>

AdminWindow::AdminWindow(const UserSession& session, QWidget* parent)
	: QMainWindow(parent), m_session(session) {
	ui.setupUi(this);

	this->showMaximized();

	setWindowTitle("АРМ Администратора — " + m_session.fullName);
	statusBar()->showMessage("Активная смена: " + m_session.fullName + " | БД: Подключено");

	auto* logoutShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
	connect(logoutShortcut, &QShortcut::activated, this, [this]() {
		emit logoutRequested();
		this->close();
		});

	setupValidatorsAndDefaults();
	setupTables();

	// Статусы рейсов (строго по ENUM из БД)
	ui.cbInstStatus->addItems({
		"scheduled", "check_in", "boarding", "departed", "arrived", "delayed", "cancelled"
		});

	// Чекбокс фактического времени (Вкладка 1)
	connect(ui.chkActualTimes, &QCheckBox::toggled, this, [this](bool checked) {
		ui.dteActualDep->setEnabled(checked);
		ui.dteActualArr->setEnabled(checked);
		});

	// Кнопки Вкладки 1 (Расписание)
	connect(ui.btnAddInstance, &QPushButton::clicked, this, &AdminWindow::onAddInstance);
	connect(ui.btnUpdateInstance, &QPushButton::clicked, this, &AdminWindow::onUpdateInstance);
	connect(ui.btnShowManifest, &QPushButton::clicked, this, &AdminWindow::onShowManifest);

	// Кнопки Вкладки 2 (Маршруты)
	connect(ui.btnAddRoute, &QPushButton::clicked, this, &AdminWindow::onAddRoute);
	connect(ui.btnUpdateRoute, &QPushButton::clicked, this, &AdminWindow::onUpdateRoute);
	connect(ui.btnDeleteRoute, &QPushButton::clicked, this, &AdminWindow::onDeleteRoute);

	// Кнопки Вкладки 3 (ВС и Аэропорты)
	connect(ui.btnAddAircraft, &QPushButton::clicked, this, &AdminWindow::onAddAircraft);
	connect(ui.btnUpdateAircraft, &QPushButton::clicked, this, &AdminWindow::onUpdateAircraft);
	connect(ui.btnDeleteAircraft, &QPushButton::clicked, this, &AdminWindow::onDeleteAircraft);

	connect(ui.btnAddAirport, &QPushButton::clicked, this, &AdminWindow::onAddAirport);
	connect(ui.btnUpdateAirport, &QPushButton::clicked, this, &AdminWindow::onUpdateAirport);
	connect(ui.btnDeleteAirport, &QPushButton::clicked, this, &AdminWindow::onDeleteAirport);

	// Кнопки Вкладки 4 (Персонал)
	connect(ui.btnAddEmployee, &QPushButton::clicked, this, &AdminWindow::onAddEmployee);
	connect(ui.btnUpdateEmployee, &QPushButton::clicked, this, &AdminWindow::onUpdateEmployee);

	refreshAllData();
}

AdminWindow::~AdminWindow() {}

void AdminWindow::setupValidatorsAndDefaults() {
	// Валидатор часового пояса строго по CHECK из БД
	QRegularExpression rxTz("^UTC [+-]([0-9]|1[0-4])\\.(0|5|75)$");
	ui.leApTimezone->setValidator(new QRegularExpressionValidator(rxTz, this));
	ui.leApTimezone->setText("UTC +3.0");

	// Диапазоны спинбоксов ВС
	ui.sbTotalRows->setRange(1, 100);
	ui.sbBusinessRows->setRange(0, 99);
	ui.sbSeatsPerRow->setRange(2, 10);
	ui.sbSeatsPerRow->setValue(6);

	// Даты по умолчанию для расписания
	ui.deInstDate->setDate(QDate::currentDate());
	ui.dteActualDep->setDateTime(QDateTime::currentDateTime());
	ui.dteActualArr->setDateTime(QDateTime::currentDateTime());
	ui.dteActualDep->setEnabled(false);
	ui.dteActualArr->setEnabled(false);
}

void AdminWindow::setupTables() {
	m_scheduleModel = new QSqlQueryModel(this);
	m_routesModel = new QSqlQueryModel(this);
	m_aircraftsModel = new QSqlQueryModel(this);
	m_airportsModel = new QSqlQueryModel(this);
	m_staffModel = new QSqlQueryModel(this);

	auto configureView = [](QTableView* tv, QSqlQueryModel* model) {
		tv->setModel(model);
		tv->setSelectionBehavior(QAbstractItemView::SelectRows);
		tv->setSelectionMode(QAbstractItemView::SingleSelection);
		tv->setEditTriggers(QAbstractItemView::NoEditTriggers);
		tv->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
		tv->horizontalHeader()->setStretchLastSection(false);
		tv->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
		tv->setWordWrap(false);
		tv->verticalHeader()->setVisible(false);
		};

	configureView(ui.tvSchedule, m_scheduleModel);
	configureView(ui.tvRoutes, m_routesModel);
	configureView(ui.tvAircrafts, m_aircraftsModel);
	configureView(ui.tvAirports, m_airportsModel);
	configureView(ui.tvStaff, m_staffModel);

	// Привязка выбора строк в таблицах
	connect(ui.tvSchedule->selectionModel(), &QItemSelectionModel::currentRowChanged,
		this, &AdminWindow::onScheduleRowChanged);
	connect(ui.tvRoutes->selectionModel(), &QItemSelectionModel::currentRowChanged,
		this, &AdminWindow::onRouteRowChanged);
	connect(ui.tvAircrafts->selectionModel(), &QItemSelectionModel::currentRowChanged,
		this, &AdminWindow::onAircraftRowChanged);
	connect(ui.tvAirports->selectionModel(), &QItemSelectionModel::currentRowChanged,
		this, &AdminWindow::onAirportRowChanged);
	connect(ui.tvStaff->selectionModel(), &QItemSelectionModel::currentRowChanged,
		this, &AdminWindow::onStaffRowChanged);
}

void AdminWindow::refreshAllData() {
	refreshAircrafts();
	refreshAirports();
	refreshStaff();
	refreshRoutes();
	refreshSchedule();
	refreshComboBoxes();
}

void AdminWindow::showDbError(const QSqlQuery& query, const QString& title) {
	QString err = query.lastError().databaseText();
	if (err.isEmpty()) {
		err = query.lastError().text();
	}

	if (err.contains(QChar(0x00D0)) || err.contains(QChar(0x00D1))) {
		err = QString::fromUtf8(err.toLatin1());
	}

	QMessageBox::warning(this, title, err);
}

QString AdminWindow::hashPassword(const QString& plainPassword) const {
	QByteArray hashBytes = QCryptographicHash::hash(plainPassword.toUtf8(), QCryptographicHash::Sha256);
	return QString::fromLatin1(hashBytes.toHex()).toLower();
}

// =====================================================================
// ВКЛАДКА 1: РАСПИСАНИЕ РЕЙСОВ (flights_instances + v_flight_load)
// =====================================================================

void AdminWindow::refreshSchedule() {
	m_scheduleModel->setQuery(
		"SELECT fi.id, fi.flight_id, fi.aircraft_id, "
		"fi.dep_date AS 'Дата', "
		"f.flight_number AS 'Рейс', "
		"CONCAT(dep.iata_code, ' -> ', arr.iata_code) AS 'Маршрут', "
		"TIME_FORMAT(f.scheduled_dep_time, '%H:%i') AS 'Вылет (план)', "
		"TIME_FORMAT(f.scheduled_arr_time, '%H:%i') AS 'Прилёт (план)', "
		"COALESCE(fi.gate, '—') AS 'Гейт', "
		"fi.status AS 'Статус', "
		"CONCAT(a.model, ' [', a.tail_number, ']') AS 'Борт', "
		"CONCAT(vl.sold_tickets, ' / ', vl.total_capacity) AS 'Загрузка', "
		"fi.actual_dep_time, fi.actual_arr_time "
		"FROM flights_instances fi "
		"JOIN flights f ON fi.flight_id = f.id "
		"JOIN airports dep ON f.dep_airport_id = dep.id "
		"JOIN airports arr ON f.arr_airport_id = arr.id "
		"JOIN aircrafts a ON fi.aircraft_id = a.id "
		"LEFT JOIN v_flight_load vl ON vl.instance_id = fi.id "
		"ORDER BY fi.dep_date DESC, f.scheduled_dep_time ASC",
		DBManager::instance().database()
	);
	ui.tvSchedule->hideColumn(0);  // id
	ui.tvSchedule->hideColumn(1);  // flight_id
	ui.tvSchedule->hideColumn(2);  // aircraft_id
	ui.tvSchedule->hideColumn(12); // actual_dep_time
	ui.tvSchedule->hideColumn(13); // actual_arr_time
	m_selectedInstanceId = -1;
}

void AdminWindow::onScheduleRowChanged(const QModelIndex& current, const QModelIndex&) {
	if (!current.isValid()) return;
	int row = current.row();
	m_selectedInstanceId = m_scheduleModel->data(m_scheduleModel->index(row, 0)).toInt();
	int flightId = m_scheduleModel->data(m_scheduleModel->index(row, 1)).toInt();
	int aircraftId = m_scheduleModel->data(m_scheduleModel->index(row, 2)).toInt();

	int flIdx = ui.cbInstFlight->findData(flightId);
	if (flIdx >= 0) ui.cbInstFlight->setCurrentIndex(flIdx);

	int acIdx = ui.cbInstAircraft->findData(aircraftId);
	if (acIdx >= 0) ui.cbInstAircraft->setCurrentIndex(acIdx);

	ui.deInstDate->setDate(m_scheduleModel->data(m_scheduleModel->index(row, 3)).toDate());

	QString gate = m_scheduleModel->data(m_scheduleModel->index(row, 8)).toString();
	ui.leInstGate->setText(gate == "—" ? "" : gate);

	QString status = m_scheduleModel->data(m_scheduleModel->index(row, 9)).toString();
	ui.cbInstStatus->setCurrentText(status);

	QVariant actDep = m_scheduleModel->data(m_scheduleModel->index(row, 12));
	QVariant actArr = m_scheduleModel->data(m_scheduleModel->index(row, 13));

	if (!actDep.isNull() || !actArr.isNull()) {
		ui.chkActualTimes->setChecked(true);
		if (!actDep.isNull()) ui.dteActualDep->setDateTime(actDep.toDateTime());
		if (!actArr.isNull()) ui.dteActualArr->setDateTime(actArr.toDateTime());
	}
	else {
		ui.chkActualTimes->setChecked(false);
	}
}

void AdminWindow::onAddInstance() {
	QString gate = ui.leInstGate->text().trimmed().toUpper();

	QSqlQuery q(DBManager::instance().database());
	q.prepare("INSERT INTO flights_instances (flight_id, aircraft_id, dep_date, actual_dep_time, actual_arr_time, status, gate) "
		"VALUES (:fid, :aid, :ddate, :adep, :aarr, :status, :gate)");
	q.bindValue(":fid", ui.cbInstFlight->currentData());
	q.bindValue(":aid", ui.cbInstAircraft->currentData());
	q.bindValue(":ddate", ui.deInstDate->date().toString("yyyy-MM-dd"));
	q.bindValue(":status", ui.cbInstStatus->currentText());
	q.bindValue(":gate", gate.isEmpty() ? QVariant() : gate);

	if (ui.chkActualTimes->isChecked()) {
		q.bindValue(":adep", ui.dteActualDep->dateTime().toString("yyyy-MM-dd HH:mm:ss"));
		q.bindValue(":aarr", ui.dteActualArr->dateTime().toString("yyyy-MM-dd HH:mm:ss"));
	}
	else {
		q.bindValue(":adep", QVariant());
		q.bindValue(":aarr", QVariant());
	}

	if (!q.exec()) {
		showDbError(q);
		return;
	}
	refreshSchedule();
}

void AdminWindow::onUpdateInstance() {
	if (m_selectedInstanceId < 0) return;
	QString gate = ui.leInstGate->text().trimmed().toUpper();

	QSqlQuery q(DBManager::instance().database());
	q.prepare("UPDATE flights_instances SET flight_id = :fid, aircraft_id = :aid, dep_date = :ddate, "
		"actual_dep_time = :adep, actual_arr_time = :aarr, status = :status, gate = :gate "
		"WHERE id = :id");
	q.bindValue(":fid", ui.cbInstFlight->currentData());
	q.bindValue(":aid", ui.cbInstAircraft->currentData());
	q.bindValue(":ddate", ui.deInstDate->date().toString("yyyy-MM-dd"));
	q.bindValue(":status", ui.cbInstStatus->currentText());
	q.bindValue(":gate", gate.isEmpty() ? QVariant() : gate);
	q.bindValue(":id", m_selectedInstanceId);
	if (ui.chkActualTimes->isChecked()) {
		q.bindValue(":adep", ui.dteActualDep->dateTime().toString("yyyy-MM-dd HH:mm:ss"));
		q.bindValue(":aarr", ui.dteActualArr->dateTime().toString("yyyy-MM-dd HH:mm:ss"));
	}
	else {
		q.bindValue(":adep", QVariant());
		q.bindValue(":aarr", QVariant());
	}
	if (!q.exec()) {
		showDbError(q);
		return;
	}
	refreshSchedule();
}
void AdminWindow::onShowManifest() {
	if (m_selectedInstanceId < 0) {
		QMessageBox::information(this, "Манифест рейса", "Сначала выберите рейс в таблице расписания.");
		return;
	}
	QDialog dlg(this);
	dlg.setWindowTitle("Манифест пассажиров рейса");
	dlg.resize(900, 480);
	auto* layout = new QVBoxLayout(&dlg);
	auto* tvManifest = new QTableView(&dlg);
	tvManifest->setSelectionBehavior(QAbstractItemView::SelectRows);
	tvManifest->setEditTriggers(QAbstractItemView::NoEditTriggers);
	tvManifest->verticalHeader()->setVisible(false);
	tvManifest->horizontalHeader()->setStretchLastSection(true);
	auto* model = new QSqlQueryModel(&dlg);
	QSqlQuery q(DBManager::instance().database());
	q.prepare(
		"SELECT ticket_number AS 'Билет', fare_condition AS 'Класс', ticket_status AS 'Статус билета', "
		"passport_number AS 'Паспорт', CONCAT(last_name, ' ', first_name) AS 'Пассажир', "
		"COALESCE(seat_no, '—') AS 'Место', COALESCE(gate, '—') AS 'Гейт', "
		"CASE WHEN has_boarded = 1 THEN 'На борту' ELSE 'Ожидается' END AS 'Посадка', "
		"baggage_pieces AS 'Мест багажа', total_baggage_kg AS 'Вес багажа (кг)' "
		"FROM v_passenger_manifest WHERE flight_instance_id = :id ORDER BY last_name"
	);
	q.bindValue(":id", m_selectedInstanceId);
	q.exec();
	model->setQuery(std::move(q));
	tvManifest->setModel(model);
	layout->addWidget(tvManifest);
	dlg.exec();
}
// =====================================================================
// ВКЛАДКА 2: МАРШРУТЫ (flights)
// =====================================================================
void AdminWindow::refreshRoutes() {
	m_routesModel->setQuery(
		"SELECT f.id, f.dep_airport_id, f.arr_airport_id, "
		"f.flight_number AS 'Рейс', "
		"CONCAT(dep.iata_code, ' (', dep.city, ')') AS 'Вылет из', "
		"CONCAT(arr.iata_code, ' (', arr.city, ')') AS 'Прилёт в', "
		"TIME_FORMAT(f.scheduled_dep_time, '%H:%i') AS 'План. вылет', "
		"TIME_FORMAT(f.scheduled_arr_time, '%H:%i') AS 'План. прилёт' "
		"FROM flights f "
		"JOIN airports dep ON f.dep_airport_id = dep.id "
		"JOIN airports arr ON f.arr_airport_id = arr.id "
		"ORDER BY f.flight_number",
		DBManager::instance().database()
	);
	ui.tvRoutes->hideColumn(0);
	ui.tvRoutes->hideColumn(1);
	ui.tvRoutes->hideColumn(2);
	m_selectedRouteId = -1;
}
void AdminWindow::onRouteRowChanged(const QModelIndex& current, const QModelIndex&) {
	if (!current.isValid()) return;
	int row = current.row();
	m_selectedRouteId = m_routesModel->data(m_routesModel->index(row, 0)).toInt();
	int depId = m_routesModel->data(m_routesModel->index(row, 1)).toInt();
	int arrId = m_routesModel->data(m_routesModel->index(row, 2)).toInt();
	ui.leFlightNumber->setText(m_routesModel->data(m_routesModel->index(row, 3)).toString());
	int depIdx = ui.cbDepAirport->findData(depId);
	if (depIdx >= 0) ui.cbDepAirport->setCurrentIndex(depIdx);
	int arrIdx = ui.cbArrAirport->findData(arrId);
	if (arrIdx >= 0) ui.cbArrAirport->setCurrentIndex(arrIdx);
	QString depTimeStr = m_routesModel->data(m_routesModel->index(row, 6)).toString();
	QString arrTimeStr = m_routesModel->data(m_routesModel->index(row, 7)).toString();
	ui.teSchedDep->setTime(QTime::fromString(depTimeStr, "HH:mm"));
	ui.teSchedArr->setTime(QTime::fromString(arrTimeStr, "HH:mm"));
}
void AdminWindow::onAddRoute() {
	QString flightNum = ui.leFlightNumber->text().trimmed().toUpper();
	if (flightNum.isEmpty()) {
		QMessageBox::warning(this, "Проверка ввода", "Укажите номер рейса.");
		return;
	}
	QSqlQuery q(DBManager::instance().database());
	q.prepare("INSERT INTO flights (flight_number, dep_airport_id, arr_airport_id, scheduled_dep_time, scheduled_arr_time) "
		"VALUES (:num, :dep, :arr, :tdep, :tarr)");
	q.bindValue(":num", flightNum);
	q.bindValue(":dep", ui.cbDepAirport->currentData());
	q.bindValue(":arr", ui.cbArrAirport->currentData());
	q.bindValue(":tdep", ui.teSchedDep->time().toString("HH:mm:ss"));
	q.bindValue(":tarr", ui.teSchedArr->time().toString("HH:mm:ss"));
	if (!q.exec()) {
		showDbError(q);
		return;
	}
	refreshRoutes();
	refreshComboBoxes();
}
void AdminWindow::onUpdateRoute() {
	if (m_selectedRouteId < 0) return;
	QSqlQuery q(DBManager::instance().database());
	q.prepare("UPDATE flights SET flight_number = :num, dep_airport_id = :dep, arr_airport_id = :arr, "
		"scheduled_dep_time = :tdep, scheduled_arr_time = :tarr WHERE id = :id");
	q.bindValue(":num", ui.leFlightNumber->text().trimmed().toUpper());
	q.bindValue(":dep", ui.cbDepAirport->currentData());
	q.bindValue(":arr", ui.cbArrAirport->currentData());
	q.bindValue(":tdep", ui.teSchedDep->time().toString("HH:mm:ss"));
	q.bindValue(":tarr", ui.teSchedArr->time().toString("HH:mm:ss"));
	q.bindValue(":id", m_selectedRouteId);
	if (!q.exec()) {
		showDbError(q);
		return;
	}
	refreshRoutes();
	refreshComboBoxes();
	refreshSchedule();
}
void AdminWindow::onDeleteRoute() {
	if (m_selectedRouteId < 0) return;
	if (QMessageBox::question(this, "Подтверждение", "Удалить выбранный регулярный маршрут?") != QMessageBox::Yes) {
		return;
	}
	QSqlQuery q(DBManager::instance().database());
	q.prepare("DELETE FROM flights WHERE id = :id");
	q.bindValue(":id", m_selectedRouteId);
	if (!q.exec()) {
		showDbError(q, "Невозможно удалить маршрут (по нему уже назначены рейсы в расписании)");
		return;
	}
	refreshRoutes();
	refreshComboBoxes();
}
// =====================================================================
// ВКЛАДКА 3: ВОЗДУШНЫЕ СУДА (aircrafts)
// =====================================================================
void AdminWindow::refreshAircrafts() {
	m_aircraftsModel->setQuery(
		"SELECT id, model AS 'Модель', tail_number AS 'Бортовой №', "
		"total_rows AS 'Всего рядов', business_rows AS 'Бизнес', "
		"seats_per_row AS 'Мест в ряду', "
		"(total_rows * seats_per_row) AS 'Вместимость' "
		"FROM aircrafts ORDER BY id DESC",
		DBManager::instance().database()
	);
	ui.tvAircrafts->hideColumn(0);
	m_selectedAircraftId = -1;
}
void AdminWindow::onAircraftRowChanged(const QModelIndex& current, const QModelIndex&) {
	if (!current.isValid()) return;
	int row = current.row();
	m_selectedAircraftId = m_aircraftsModel->data(m_aircraftsModel->index(row, 0)).toInt();
	ui.leAcModel->setText(m_aircraftsModel->data(m_aircraftsModel->index(row, 1)).toString());
	ui.leAcTail->setText(m_aircraftsModel->data(m_aircraftsModel->index(row, 2)).toString());
	ui.sbTotalRows->setValue(m_aircraftsModel->data(m_aircraftsModel->index(row, 3)).toInt());
	ui.sbBusinessRows->setValue(m_aircraftsModel->data(m_aircraftsModel->index(row, 4)).toInt());
	ui.sbSeatsPerRow->setValue(m_aircraftsModel->data(m_aircraftsModel->index(row, 5)).toInt());
}
void AdminWindow::onAddAircraft() {
	QString model = ui.leAcModel->text().trimmed();
	QString tail = ui.leAcTail->text().trimmed().toUpper();
	if (model.isEmpty() || tail.isEmpty()) {
		QMessageBox::warning(this, "Проверка ввода", "Заполните модель ВС и бортовой номер.");
		return;
	}
	QSqlQuery q(DBManager::instance().database());
	q.prepare("INSERT INTO aircrafts (model, tail_number, total_rows, business_rows, seats_per_row) "
		"VALUES (:model, :tail, :total, :biz, :seats)");
	q.bindValue(":model", model);
	q.bindValue(":tail", tail);
	q.bindValue(":total", ui.sbTotalRows->value());
	q.bindValue(":biz", ui.sbBusinessRows->value());
	q.bindValue(":seats", ui.sbSeatsPerRow->value());
	if (!q.exec()) {
		showDbError(q);
		return;
	}
	refreshAircrafts();
	refreshComboBoxes();
}
void AdminWindow::onUpdateAircraft() {
	if (m_selectedAircraftId < 0) return;
	QSqlQuery q(DBManager::instance().database());
	q.prepare("UPDATE aircrafts SET model = :model, tail_number = :tail, "
		"total_rows = :total, business_rows = :biz, seats_per_row = :seats "
		"WHERE id = :id");
	q.bindValue(":model", ui.leAcModel->text().trimmed());
	q.bindValue(":tail", ui.leAcTail->text().trimmed().toUpper());
	q.bindValue(":total", ui.sbTotalRows->value());
	q.bindValue(":biz", ui.sbBusinessRows->value());
	q.bindValue(":seats", ui.sbSeatsPerRow->value());
	q.bindValue(":id", m_selectedAircraftId);
	if (!q.exec()) {
		showDbError(q);
		return;
	}
	refreshAircrafts();
	refreshComboBoxes();
}
void AdminWindow::onDeleteAircraft() {
	if (m_selectedAircraftId < 0) return;
	if (QMessageBox::question(this, "Подтверждение", "Удалить выбранное воздушное судно?") != QMessageBox::Yes) {
		return;
	}
	QSqlQuery q(DBManager::instance().database());
	q.prepare("DELETE FROM aircrafts WHERE id = :id");
	q.bindValue(":id", m_selectedAircraftId);
	if (!q.exec()) {
		showDbError(q, "Невозможно удалить ВС (возможно, оно назначено на рейсы)");
		return;
	}
	refreshAircrafts();
	refreshComboBoxes();
}
// =====================================================================
// ВКЛАДКА 3: АЭРОПОРТЫ (airports)
// =====================================================================
void AdminWindow::refreshAirports() {
	m_airportsModel->setQuery(
		"SELECT id, iata_code AS 'IATA', airport_name AS 'Название', "
		"city AS 'Город', country AS 'Страна', timezone AS 'Часовой пояс' "
		"FROM airports ORDER BY iata_code",
		DBManager::instance().database()
	);
	ui.tvAirports->hideColumn(0);
	m_selectedAirportId = -1;
}
void AdminWindow::onAirportRowChanged(const QModelIndex& current, const QModelIndex&) {
	if (!current.isValid()) return;
	int row = current.row();
	m_selectedAirportId = m_airportsModel->data(m_airportsModel->index(row, 0)).toInt();
	ui.leApIata->setText(m_airportsModel->data(m_airportsModel->index(row, 1)).toString());
	ui.leApName->setText(m_airportsModel->data(m_airportsModel->index(row, 2)).toString());
	ui.leApCity->setText(m_airportsModel->data(m_airportsModel->index(row, 3)).toString());
	ui.leApCountry->setText(m_airportsModel->data(m_airportsModel->index(row, 4)).toString());
	ui.leApTimezone->setText(m_airportsModel->data(m_airportsModel->index(row, 5)).toString());
}
void AdminWindow::onAddAirport() {
	QString iata = ui.leApIata->text().trimmed().toUpper();
	if (iata.length() != 3 || !ui.leApTimezone->hasAcceptableInput()) {
		QMessageBox::warning(this, "Проверка ввода", "Код IATA должен состоять из 3 латинских букв, а часовой пояс иметь формат 'UTC +3.0'.");
		return;
	}
	QSqlQuery q(DBManager::instance().database());
	q.prepare("INSERT INTO airports (iata_code, airport_name, city, country, timezone) "
		"VALUES (:iata, :name, :city, :country, :tz)");
	q.bindValue(":iata", iata);
	q.bindValue(":name", ui.leApName->text().trimmed());
	q.bindValue(":city", ui.leApCity->text().trimmed());
	q.bindValue(":country", ui.leApCountry->text().trimmed());
	q.bindValue(":tz", ui.leApTimezone->text().trimmed());
	if (!q.exec()) {
		showDbError(q);
		return;
	}
	refreshAirports();
	refreshComboBoxes();
}
void AdminWindow::onUpdateAirport() {
	if (m_selectedAirportId < 0) return;
	if (!ui.leApTimezone->hasAcceptableInput()) {
		QMessageBox::warning(this, "Проверка ввода", "Некорректный формат часового пояса (пример: UTC +3.0).");
		return;
	}
	QSqlQuery q(DBManager::instance().database());
	q.prepare("UPDATE airports SET iata_code = :iata, airport_name = :name, "
		"city = :city, country = :country, timezone = :tz WHERE id = :id");
	q.bindValue(":iata", ui.leApIata->text().trimmed().toUpper());
	q.bindValue(":name", ui.leApName->text().trimmed());
	q.bindValue(":city", ui.leApCity->text().trimmed());
	q.bindValue(":country", ui.leApCountry->text().trimmed());
	q.bindValue(":tz", ui.leApTimezone->text().trimmed());
	q.bindValue(":id", m_selectedAirportId);
	if (!q.exec()) {
		showDbError(q);
		return;
	}
	refreshAirports();
	refreshComboBoxes();
}
void AdminWindow::onDeleteAirport() {
	if (m_selectedAirportId < 0) return;
	if (QMessageBox::question(this, "Подтверждение", "Удалить выбранный аэропорт?") != QMessageBox::Yes) {
		return;
	}
	QSqlQuery q(DBManager::instance().database());
	q.prepare("DELETE FROM airports WHERE id = :id");
	q.bindValue(":id", m_selectedAirportId);
	if (!q.exec()) {
		showDbError(q, "Невозможно удалить аэропорт (используется в маршрутах)");
		return;
	}
	refreshAirports();
	refreshComboBoxes();
}
// =====================================================================
// ВКЛАДКА 4: ПЕРСОНАЛ (employees)
// =====================================================================
void AdminWindow::refreshStaff() {
	m_staffModel->setQuery(
		"SELECT e.id, e.role_id, e.last_name AS 'Фамилия', e.first_name AS 'Имя', "
		"e.username AS 'Логин', r.name AS 'Роль', "
		"CASE WHEN e.is_active = 1 THEN 'Активен' ELSE 'Заблокирован' END AS 'Статус', "
		"e.is_active "
		"FROM employees e JOIN roles r ON e.role_id = r.id ORDER BY e.id",
		DBManager::instance().database()
	);
	ui.tvStaff->hideColumn(0);
	ui.tvStaff->hideColumn(1);
	ui.tvStaff->hideColumn(7);
	m_selectedEmployeeId = -1;
}
void AdminWindow::onStaffRowChanged(const QModelIndex& current, const QModelIndex&) {
	if (!current.isValid()) return;
	int row = current.row();
	m_selectedEmployeeId = m_staffModel->data(m_staffModel->index(row, 0)).toInt();
	int roleId = m_staffModel->data(m_staffModel->index(row, 1)).toInt();
	ui.leEmpLastName->setText(m_staffModel->data(m_staffModel->index(row, 2)).toString());
	ui.leEmpFirstName->setText(m_staffModel->data(m_staffModel->index(row, 3)).toString());
	ui.leEmpUsername->setText(m_staffModel->data(m_staffModel->index(row, 4)).toString());
	ui.leEmpPassword->clear();
	ui.chkEmpActive->setChecked(m_staffModel->data(m_staffModel->index(row, 7)).toBool());
	int roleIdx = ui.cbEmpRole->findData(roleId);
	if (roleIdx >= 0) ui.cbEmpRole->setCurrentIndex(roleIdx);
}
void AdminWindow::onAddEmployee() {
	QString lastName = ui.leEmpLastName->text().trimmed();
	QString firstName = ui.leEmpFirstName->text().trimmed();
	QString username = ui.leEmpUsername->text().trimmed();
	QString password = ui.leEmpPassword->text();
	if (lastName.isEmpty() || firstName.isEmpty() || username.isEmpty() || password.isEmpty()) {
		QMessageBox::warning(this, "Проверка ввода", "Заполните все поля, включая пароль для нового сотрудника.");
		return;
	}
	QSqlQuery q(DBManager::instance().database());
	q.prepare("INSERT INTO employees (role_id, username, password_hash, first_name, last_name, is_active) "
		"VALUES (:role, :user, :pass, :fname, :lname, :active)");
	q.bindValue(":role", ui.cbEmpRole->currentData());
	q.bindValue(":user", username);
	q.bindValue(":pass", hashPassword(password));
	q.bindValue(":fname", firstName);
	q.bindValue(":lname", lastName);
	q.bindValue(":active", ui.chkEmpActive->isChecked());
	if (!q.exec()) {
		showDbError(q);
		return;
	}
	ui.leEmpPassword->clear();
	refreshStaff();
}
void AdminWindow::onUpdateEmployee() {
	if (m_selectedEmployeeId < 0) return;
	if (m_selectedEmployeeId == m_session.employeeId && !ui.chkEmpActive->isChecked()) {
		QMessageBox::warning(this, "Ограничение безопасности", "Нельзя заблокировать собственную активную учётную запись.");
		ui.chkEmpActive->setChecked(true);
		return;
	}
	QString newPass = ui.leEmpPassword->text();
	QSqlQuery q(DBManager::instance().database());
	if (newPass.isEmpty()) {
		q.prepare("UPDATE employees SET role_id = :role, username = :user, "
			"first_name = :fname, last_name = :lname, is_active = :active WHERE id = :id");
	}
	else {
		q.prepare("UPDATE employees SET role_id = :role, username = :user, password_hash = :pass, "
			"first_name = :fname, last_name = :lname, is_active = :active WHERE id = :id");
		q.bindValue(":pass", hashPassword(newPass));
	}
	q.bindValue(":role", ui.cbEmpRole->currentData());
	q.bindValue(":user", ui.leEmpUsername->text().trimmed());
	q.bindValue(":fname", ui.leEmpFirstName->text().trimmed());
	q.bindValue(":lname", ui.leEmpLastName->text().trimmed());
	q.bindValue(":active", ui.chkEmpActive->isChecked());
	q.bindValue(":id", m_selectedEmployeeId);
	if (!q.exec()) {
		showDbError(q);
		return;
	}
	ui.leEmpPassword->clear();
	refreshStaff();
}
// =====================================================================
// ОБНОВЛЕНИЕ ВЫПАДАЮЩИХ СПИСКОВ (ComboBox)
// =====================================================================
void AdminWindow::refreshComboBoxes() {
	QSqlDatabase db = DBManager::instance().database();
	// 1. Роли
	ui.cbEmpRole->clear();
	QSqlQuery qRoles("SELECT id, name FROM roles ORDER BY id", db);
	while (qRoles.next()) {
		ui.cbEmpRole->addItem(qRoles.value(1).toString(), qRoles.value(0));
	}
	// 2. Аэропорты
	ui.cbDepAirport->clear();
	ui.cbArrAirport->clear();
	QSqlQuery qAp("SELECT id, CONCAT(iata_code, ' — ', city, ' (', airport_name, ')') FROM airports ORDER BY iata_code", db);
	while (qAp.next()) {
		ui.cbDepAirport->addItem(qAp.value(1).toString(), qAp.value(0));
		ui.cbArrAirport->addItem(qAp.value(1).toString(), qAp.value(0));
	}
	// 3. Воздушные суда
	ui.cbInstAircraft->clear();
	QSqlQuery qAc("SELECT id, CONCAT(model, ' [', tail_number, ']') FROM aircrafts ORDER BY model", db);
	while (qAc.next()) {
		ui.cbInstAircraft->addItem(qAc.value(1).toString(), qAc.value(0));
	}
	// 4. Регулярные рейсы
	ui.cbInstFlight->clear();
	QSqlQuery qFl(
		"SELECT f.id, CONCAT(f.flight_number, ': ', dep.iata_code, ' -> ', arr.iata_code, "
		"' (', TIME_FORMAT(f.scheduled_dep_time, '%H:%i'), ')') "
		"FROM flights f "
		"JOIN airports dep ON f.dep_airport_id = dep.id "
		"JOIN airports arr ON f.arr_airport_id = arr.id "
		"ORDER BY f.flight_number", db);
	while (qFl.next()) {
		ui.cbInstFlight->addItem(qFl.value(1).toString(), qFl.value(0));
	}
}