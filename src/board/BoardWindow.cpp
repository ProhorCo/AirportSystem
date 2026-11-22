#include <QShortcut>
#include <QKeySequence>
#include <QHeaderView>
#include <QTime>
#include <QSqlQuery>
#include <QSqlError>
#include <QDateTime>
#include <QScrollBar>
#include <QDebug>
#include "BoardWindow.h"
#include "common/DBManager.h"

BoardWindow::BoardWindow(const UserSession& session, QWidget *parent)
	: QWidget(parent), m_session(session) {
	ui.setupUi(this);

	setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
	setWindowState(Qt::WindowFullScreen);

	ui.tableBoard->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

	setWindowTitle("Информационное табло — " + m_session.fullName);

	auto* logoutShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
	connect(logoutShortcut, &QShortcut::activated, this, [this]() {
		emit logoutRequested();
		this->close();
		});

	m_switchTimer = new QTimer(this);
	connect(m_switchTimer, &QTimer::timeout, this, [this]() {
		BoardMode nextMode = (m_currentMode == BoardMode::Departures)
			? BoardMode::Arrivals
			: BoardMode::Departures;
		switchMode(nextMode);
		});
	m_switchTimer->start(25000);

	m_clockTimer = new QTimer(this);
	connect(m_clockTimer, &QTimer::timeout, this, &BoardWindow::updateClock);
	m_clockTimer->start(1000);
	updateClock();

	auto toggleFn = [this]() {
		switchMode(m_currentMode == BoardMode::Departures ? BoardMode::Arrivals : BoardMode::Departures);
		};
	connect(new QShortcut(QKeySequence(Qt::Key_Right), this), &QShortcut::activated, this, toggleFn);
	connect(new QShortcut(QKeySequence(Qt::Key_Left), this), &QShortcut::activated, this, toggleFn);

	m_baseAirport = DBManager::instance().getBaseAirport();	

	loadBoardData();
}

BoardWindow::~BoardWindow() {}

int BoardWindow::parseUtcOffsetSeconds(const QString& tzStr) const {
	QString clean = tzStr;
	clean.remove("UTC", Qt::CaseInsensitive);
	bool ok = false;
	double hours = clean.trimmed().toDouble(&ok);
	return ok ? static_cast<int>(hours * 3600) : 0;
}

StatusStyle BoardWindow::getStatusStyle(const QString& rawStatus) const {
	if (rawStatus == "scheduled") {
		return { "По расписанию", Qt::transparent, QColor("#E2E8F0") };
	}
	if (rawStatus == "check_in") {
		return { "Идёт регистрация", QColor("#0284C7"), Qt::white };
	}
	if (rawStatus == "boarding") {
		return { "Идёт посадка", QColor("#16A34A"), Qt::white };
	}
	if (rawStatus == "departed") {
		return { "Вылетел", QColor("#475569"), Qt::white };
	}
	if (rawStatus == "arrived") {
		return { "Прибыл", QColor("#0D9488"), Qt::white };
	}
	if (rawStatus == "delayed") {
		return { "Задержан", QColor("#D97706"), Qt::white };
	}
	if (rawStatus == "cancelled") {
		return { "Отменён", QColor("#DC2626"), Qt::white };
	}
	return { rawStatus, Qt::transparent, Qt::white };
}

void BoardWindow::loadBoardData() {
	QSqlQuery query(DBManager::instance().database());

	if (m_currentMode == BoardMode::Departures) {
		query.prepare("SELECT * FROM v_airport_board WHERE dep_iata = :iata ORDER BY dep_date, scheduled_dep_time");
	}
	else {
		query.prepare("SELECT * FROM v_airport_board WHERE arr_iata = :iata ORDER BY dep_date, scheduled_arr_time");
	}
	query.bindValue(":iata", m_baseAirport);

	if (!query.exec()) {
		qDebug() << "Board query error:" << query.lastError().text();
		return;
	}

	int scrollPos = ui.tableBoard->verticalScrollBar()->value();
	ui.tableBoard->setRowCount(0);

	const bool isDep = (m_currentMode == BoardMode::Departures);

	while (query.next()) {
		int row = ui.tableBoard->rowCount();
		ui.tableBoard->insertRow(row);

		QString flightNum = query.value("flight_number").toString();
		QString city = query.value(isDep ? "arr_city" : "dep_city").toString();
		QString iata = query.value(isDep ? "arr_iata" : "dep_iata").toString();
		QString direction = QString("%1 (%2)").arg(city, iata);

		QDate depDate = query.value("dep_date").toDate();
		QTime schedTime = query.value(isDep ? "scheduled_dep_time" : "scheduled_arr_time").toTime();
		QVariant actualV = query.value(isDep ? "actual_dep_time" : "actual_arr_time");

		QString baseTz = query.value(isDep ? "dep_timezone" : "arr_timezone").toString();
		QString targetTz = query.value(isDep ? "arr_timezone" : "dep_timezone").toString();

		QDateTime baseDt(depDate, schedTime);
		int diffSec = parseUtcOffsetSeconds(targetTz) - parseUtcOffsetSeconds(baseTz);
		QDateTime localDt = baseDt.addSecs(diffSec);

		QString localTimeStr = localDt.toString("HH:mm");
		if (localDt.date() > baseDt.date()) {
			localTimeStr += " (+1 д.)";
		}
		else if (localDt.date() < baseDt.date()) {
			localTimeStr += " (-1 д.)";
		}

		QString actualTimeStr = "—";
		if (!actualV.isNull() && actualV.toTime().isValid()) {
			actualTimeStr = actualV.toTime().toString("HH:mm");
		}

		QString gate = query.value("gate").toString().trimmed();
		if (gate.isEmpty()) {
			gate = "—";
		}

		StatusStyle statusStyle = getStatusStyle(query.value("status").toString());

		QStringList cells = {
			flightNum,
			direction,
			schedTime.toString("HH:mm"),
			localTimeStr,
			actualTimeStr,
			gate,
			statusStyle.text
		};

		for (int col = 0; col < cells.size(); col++) {
			auto* item = new QTableWidgetItem(cells[col]);
			item->setTextAlignment(col == 1 ? (Qt::AlignVCenter | Qt::AlignLeft) : Qt::AlignCenter);

			if (col == 6) {
				if (statusStyle.bgColor != Qt::transparent) {
					item->setBackground(statusStyle.bgColor);
				}
				item->setForeground(statusStyle.textColor);
			}
			ui.tableBoard->setItem(row, col, item);
		}
	}

	ui.tableBoard->verticalScrollBar()->setValue(scrollPos);
}

void BoardWindow::switchMode(BoardMode newMode) {
	m_currentMode = newMode;

	ui.labelMode->setText((newMode == BoardMode::Departures
		? "Вылет"
		: "Прилет")
	);
	ui.tableBoard->setHorizontalHeaderItem(1, 
		new QTableWidgetItem(newMode == BoardMode::Departures 
		? "Куда" 
		: "Откуда")
	);
	
	m_switchTimer->start(25000);

	loadBoardData();
}

void BoardWindow::updateClock() {
	ui.labelClock->setText(QTime::currentTime().toString("HH:mm:ss"));
}

