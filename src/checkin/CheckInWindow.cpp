#include "CheckInWindow.h"
#include "common/DBManager.h"
#include "common/PDFGenerator.h"

#include <QShortcut>
#include <QKeySequence>
#include <QSqlQuery>
#include <QSqlError>
#include <QMessageBox>
#include <QDateTime>
#include <QRandomGenerator>

CheckInWindow::CheckInWindow(const UserSession& session, QWidget* parent)
    : QMainWindow(parent), m_session(session) {
    ui.setupUi(this);
    this->showMaximized();
    ui.splitter->setSizes({ 300, 450, 250 });

    setWindowTitle("Стойка регистрации — " + m_session.fullName);
    statusBar()->showMessage("Активная смена: " + m_session.fullName + " | БД: Подключено");

    auto* logoutShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(logoutShortcut, &QShortcut::activated, this, [this]() {
        emit logoutRequested();
        this->close();
        });

    setupModels();
    setupConnections();
    updateActionPanelState();
    loadFlights();
}

CheckInWindow::~CheckInWindow() {}

QString CheckInWindow::formatDbError(const QString& rawError) const {
    QString err = rawError;
    if (err.contains(QChar(0x00D0)) || err.contains(QChar(0x00D1))) {
        err = QString::fromUtf8(err.toLatin1());
    }
    return err;
}

void CheckInWindow::setupModels() {
    // 1. Рейсы
    m_flightsModel = new QStandardItemModel(this);
    m_flightsModel->setHorizontalHeaderLabels({ "ID", "Рейс", "Направление", "Вылет", "Гейт", "Статус" });
    m_flightsProxy = new QSortFilterProxyModel(this);
    m_flightsProxy->setSourceModel(m_flightsModel);
    m_flightsProxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_flightsProxy->setFilterKeyColumn(-1);
    ui.tblFlights->setModel(m_flightsProxy);
    ui.tblFlights->hideColumn(0);
    ui.tblFlights->horizontalHeader()->setStretchLastSection(true);

    // 2. Пассажиры
    m_passengersModel = new QStandardItemModel(this);
    m_passengersModel->setHorizontalHeaderLabels({ "TicketID", "Билет", "Пассажир", "Паспорт", "Класс", "Место", "Статус" });
    m_passengersProxy = new QSortFilterProxyModel(this);
    m_passengersProxy->setSourceModel(m_passengersModel);
    m_passengersProxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_passengersProxy->setFilterKeyColumn(-1);
    ui.tblPassengers->setModel(m_passengersProxy);
    ui.tblPassengers->hideColumn(0);
    ui.tblPassengers->horizontalHeader()->setStretchLastSection(true);

    // 3. Багаж
    m_baggageModel = new QStandardItemModel(this);
    m_baggageModel->setHorizontalHeaderLabels({ "ID", "Багажная бирка", "Вес (кг)", "Статус" });
    ui.tblBaggage->setModel(m_baggageModel);
    ui.tblBaggage->hideColumn(0);
    ui.tblBaggage->horizontalHeader()->setStretchLastSection(true);

    ui.tblFlights->verticalHeader()->setVisible(false);
    ui.tblPassengers->verticalHeader()->setVisible(false);
    ui.tblBaggage->verticalHeader()->setVisible(false);
}

void CheckInWindow::setupConnections() {
    connect(ui.btnRefreshFlights, &QPushButton::clicked, this, &CheckInWindow::loadFlights);
    connect(ui.editFlightSearch, &QLineEdit::textChanged, m_flightsProxy, &QSortFilterProxyModel::setFilterFixedString);
    connect(ui.tblFlights->selectionModel(), &QItemSelectionModel::selectionChanged, this, &CheckInWindow::onFlightSelected);

    connect(ui.btnRefreshPassengers, &QPushButton::clicked, this, &CheckInWindow::loadPassengers);
    connect(ui.editPassengerSearch, &QLineEdit::textChanged, m_passengersProxy, &QSortFilterProxyModel::setFilterFixedString);
    connect(ui.tblPassengers->selectionModel(), &QItemSelectionModel::selectionChanged, this, &CheckInWindow::onPassengerSelected);

    connect(ui.btnAutoSeat, &QPushButton::clicked, this, &CheckInWindow::onAutoSeatClicked);
    connect(ui.btnIssueBP, &QPushButton::clicked, this, &CheckInWindow::onIssueBoardingPass);
    connect(ui.btnCancelBP, &QPushButton::clicked, this, &CheckInWindow::onCancelBoardingPass);
    connect(ui.btnPrintBP, &QPushButton::clicked, this, &CheckInWindow::onPrintBoardingPass);

    connect(ui.btnAddBaggage, &QPushButton::clicked, this, &CheckInWindow::onAddBaggage);
    connect(ui.btnRemoveBaggage, &QPushButton::clicked, this, &CheckInWindow::onRemoveBaggage);
}

void CheckInWindow::loadFlights() {
    m_flightsModel->removeRows(0, m_flightsModel->rowCount());
    m_selectedInstanceId = -1;
    m_passengersModel->removeRows(0, m_passengersModel->rowCount());
    updateActionPanelState();

    QSqlQuery query(DBManager::instance().database());
    query.prepare(R"(
        SELECT fi.id, f.flight_number, dep.iata_code, dep.city, arr.iata_code, arr.city,
               fi.dep_date, f.scheduled_dep_time, fi.gate, fi.status,
               a.total_rows, a.business_rows, a.seats_per_row
        FROM flights_instances fi
        JOIN flights f ON fi.flight_id = f.id
        JOIN airports dep ON f.dep_airport_id = dep.id
        JOIN airports arr ON f.arr_airport_id = arr.id
        JOIN aircrafts a ON fi.aircraft_id = a.id
        WHERE dep.iata_code = :baseIata
          AND fi.status IN ('check_in', 'boarding', 'delayed')
        ORDER BY fi.dep_date ASC, f.scheduled_dep_time ASC
    )");
    query.bindValue(":baseIata", DBManager::instance().getBaseAirport());

    if (!query.exec()) {
        QMessageBox::critical(this, "Ошибка БД", formatDbError(query.lastError().databaseText()));
        return;
    }

    while (query.next()) {
        int id = query.value(0).toInt();
        QString flightNum = query.value(1).toString();
        QString depIata = query.value(2).toString();
        QString depCity = query.value(3).toString();
        QString arrIata = query.value(4).toString();
        QString arrCity = query.value(5).toString();
        QString depDate = query.value(6).toDate().toString("dd.MM.yyyy");
        QString depTime = query.value(7).toTime().toString("HH:mm");
        QString gate = query.value(8).toString();
        QString status = query.value(9).toString();

        auto* idItem = new QStandardItem(QString::number(id));
        idItem->setData(id, Qt::UserRole);
        idItem->setData(depIata, Qt::UserRole + 1);
        idItem->setData(depCity, Qt::UserRole + 2);
        idItem->setData(arrIata, Qt::UserRole + 3);
        idItem->setData(arrCity, Qt::UserRole + 4);
        idItem->setData(depDate, Qt::UserRole + 5);
        idItem->setData(depTime, Qt::UserRole + 6);
        idItem->setData(gate, Qt::UserRole + 7);
        idItem->setData(query.value(10).toInt(), Qt::UserRole + 8); // total_rows
        idItem->setData(query.value(11).toInt(), Qt::UserRole + 9); // business_rows
        idItem->setData(query.value(12).toInt(), Qt::UserRole + 10); // seats_per_row

        QList<QStandardItem*> row = {
            idItem,
            new QStandardItem(flightNum),
            new QStandardItem(QString("%1 (%2)").arg(arrCity, arrIata)),
            new QStandardItem(QString("%1 %2").arg(depDate, depTime)),
            new QStandardItem(gate.isEmpty() ? "—" : gate),
            new QStandardItem(status)
        };
        m_flightsModel->appendRow(row);
    }
}

void CheckInWindow::onFlightSelected() {
    auto indexes = ui.tblFlights->selectionModel()->selectedRows();
    if (indexes.isEmpty()) {
        m_selectedInstanceId = -1;
        m_passengersModel->removeRows(0, m_passengersModel->rowCount());
        updateActionPanelState();
        return;
    }

    QModelIndex srcIdx = m_flightsProxy->mapToSource(indexes.first());
    QStandardItem* idItem = m_flightsModel->item(srcIdx.row(), 0);

    m_selectedInstanceId = idItem->data(Qt::UserRole).toInt();
    m_selectedFlightNumber = m_flightsModel->item(srcIdx.row(), 1)->text();
    m_selectedDepIata = idItem->data(Qt::UserRole + 1).toString();
    m_selectedDepCity = idItem->data(Qt::UserRole + 2).toString();
    m_selectedArrIata = idItem->data(Qt::UserRole + 3).toString();
    m_selectedArrCity = idItem->data(Qt::UserRole + 4).toString();
    m_selectedDepDate = idItem->data(Qt::UserRole + 5).toString();
    m_selectedDepTime = idItem->data(Qt::UserRole + 6).toString();
    m_selectedGate = idItem->data(Qt::UserRole + 7).toString();
    m_totalRows = idItem->data(Qt::UserRole + 8).toInt();
    m_businessRows = idItem->data(Qt::UserRole + 9).toInt();
    m_seatsPerRow = idItem->data(Qt::UserRole + 10).toInt();

    loadPassengers();
}

void CheckInWindow::loadPassengers() {
    int prevTicketId = m_selectedTicketId;
    m_passengersModel->removeRows(0, m_passengersModel->rowCount());
    m_selectedTicketId = -1;
    updateActionPanelState();

    if (m_selectedInstanceId <= 0) return;

    QSqlQuery query(DBManager::instance().database());
    query.prepare(R"(
        SELECT t.id, t.ticket_number, p.last_name, p.first_name, p.passport_number,
               t.fare_condition, bp.seat_no
        FROM tickets t
        JOIN passengers p ON t.passenger_id = p.id
        LEFT JOIN boarding_passes bp ON bp.ticket_id = t.id
        WHERE t.flight_instance_id = :instanceId
          AND t.status = 'paid'
        ORDER BY p.last_name ASC, p.first_name ASC
    )");
    query.bindValue(":instanceId", m_selectedInstanceId);

    if (!query.exec()) {
        QMessageBox::critical(this, "Ошибка БД", formatDbError(query.lastError().databaseText()));
        return;
    }

    int rowToSelect = -1;
    while (query.next()) {
        int ticketId = query.value(0).toInt();
        QString ticketNum = query.value(1).toString();
        QString fullName = query.value(2).toString() + " " + query.value(3).toString();
        QString passport = query.value(4).toString();
        QString fare = query.value(5).toString();
        QString seatNo = query.value(6).toString();
        bool checkedIn = !seatNo.isEmpty();

        auto* idItem = new QStandardItem(QString::number(ticketId));
        idItem->setData(ticketId, Qt::UserRole);

        QList<QStandardItem*> row = {
            idItem,
            new QStandardItem(ticketNum),
            new QStandardItem(fullName),
            new QStandardItem(passport),
            new QStandardItem(fare),
            new QStandardItem(checkedIn ? seatNo : "—"),
            new QStandardItem(checkedIn ? "Зарегистрирован" : "Ожидает")
        };
        m_passengersModel->appendRow(row);
        if (ticketId == prevTicketId) {
            rowToSelect = m_passengersModel->rowCount() - 1;
        }
    }
    if (rowToSelect >= 0) {
        QModelIndex proxyIdx = m_passengersProxy->mapFromSource(m_passengersModel->index(rowToSelect, 0));
        ui.tblPassengers->selectRow(proxyIdx.row());
    }
}
void CheckInWindow::onPassengerSelected() {
    auto indexes = ui.tblPassengers->selectionModel()->selectedRows();
    if (indexes.isEmpty()) {
        m_selectedTicketId = -1;
        updateActionPanelState();
        return;
    }
    QModelIndex srcIdx = m_passengersProxy->mapToSource(indexes.first());
    m_selectedTicketId = m_passengersModel->item(srcIdx.row(), 0)->data(Qt::UserRole).toInt();
    m_selectedTicketNumber = m_passengersModel->item(srcIdx.row(), 1)->text();
    m_selectedPassengerName = m_passengersModel->item(srcIdx.row(), 2)->text();
    m_selectedPassport = m_passengersModel->item(srcIdx.row(), 3)->text();
    m_selectedFareClass = m_passengersModel->item(srcIdx.row(), 4)->text();
    QString seatText = m_passengersModel->item(srcIdx.row(), 5)->text();
    m_isCheckedIn = (seatText != "—");
    m_selectedSeatNo = m_isCheckedIn ? seatText : QString();
    ui.lblPassengerName->setText(m_selectedPassengerName);
    ui.lblPassport->setText(m_selectedPassport);
    ui.lblFareClass->setText(m_selectedFareClass);
    ui.lblRegStatus->setText(m_isCheckedIn ? ("Зарегистрирован (место " + m_selectedSeatNo + ")") : "Не зарегистрирован");
    populateAvailableSeats(m_selectedFareClass, m_selectedSeatNo);
    loadBaggageForTicket(m_selectedTicketId);
    updateActionPanelState();
}
void CheckInWindow::populateAvailableSeats(const QString& fareCondition, const QString& currentSeat) {
    ui.cmbSeat->clear();
    // Получаем все уже занятые места на этом рейсе
    QSet<QString> occupiedSeats;
    QSqlQuery q(DBManager::instance().database());
    q.prepare(R"(
SELECT bp.seat_no
FROM boarding_passes bp
JOIN tickets t ON bp.ticket_id = t.id
WHERE t.flight_instance_id = :instanceId
)");
    q.bindValue(":instanceId", m_selectedInstanceId);
    if (q.exec()) {
        while (q.next()) {
            occupiedSeats.insert(q.value(0).toString());
        }
    }
    int startRow = (fareCondition == "Business") ? 1 : (m_businessRows + 1);
    int endRow = (fareCondition == "Business") ? m_businessRows : m_totalRows;
    if (startRow > endRow) return;
    const QString seatLetters = QString("ABCDEFGHJK").left(qBound(2, m_seatsPerRow, 10));
    // Порядок букв в ряду от центра (маятник по горизонтали)
    QList<QChar> orderedLetters;
    int midCol = seatLetters.size() / 2;
    for (int offset = 0; offset <= seatLetters.size(); ++offset) {
        if (offset == 0) {
            orderedLetters.append(seatLetters[midCol]);
        }
        else {
            if (midCol - offset >= 0) orderedLetters.append(seatLetters[midCol - offset]);
            if (midCol + offset < seatLetters.size()) orderedLetters.append(seatLetters[midCol + offset]);
        }
    }
    // Порядок рядов от центра салона (маятник по вертикали)
    QList<int> orderedRows;
    int midRow = (startRow + endRow) / 2;
    orderedRows.append(midRow);
    for (int step = 1; (midRow - step >= startRow) || (midRow + step <= endRow); ++step) {
        if (midRow + step <= endRow) orderedRows.append(midRow + step);
        if (midRow - step >= startRow) orderedRows.append(midRow - step);
    }
    // Формируем список свободных мест: первым идёт оптимальное место маятника
    if (!currentSeat.isEmpty()) {
        ui.cmbSeat->addItem(currentSeat);
    }
    for (int r : orderedRows) {
        for (QChar ch : orderedLetters) {
            QString seat = QString("%1%2").arg(r).arg(ch);
            if (!occupiedSeats.contains(seat)) {
                ui.cmbSeat->addItem(seat);
            }
        }
    }
    ui.cmbSeat->setCurrentIndex(0);
}
void CheckInWindow::onAutoSeatClicked() {
    if (ui.cmbSeat->count() > 0) {
        ui.cmbSeat->setCurrentIndex(0); // Первый элемент всегда оптимальный по маятнику
    }
}
void CheckInWindow::onIssueBoardingPass() {
    if (m_selectedTicketId <= 0 || ui.cmbSeat->currentText().isEmpty()) return;
    QString chosenSeat = ui.cmbSeat->currentText();
    QSqlQuery query(DBManager::instance().database());
    query.prepare(R"(
INSERT INTO boarding_passes (ticket_id, seat_no, gate, has_boarded)
VALUES (:ticketId, :seatNo, :gate, FALSE)
)");
    query.bindValue(":ticketId", m_selectedTicketId);
    query.bindValue(":seatNo", chosenSeat);
    query.bindValue(":gate", m_selectedGate.isEmpty() ? QVariant() : m_selectedGate);
    if (!query.exec()) {
        QMessageBox::warning(this, "Ошибка регистрации", formatDbError(query.lastError().databaseText()));
        return;
    }
    loadPassengers();
}
void CheckInWindow::onCancelBoardingPass() {
    if (m_selectedTicketId <= 0 || !m_isCheckedIn) return;
    auto reply = QMessageBox::question(this, "Подтверждение",
        "Аннулировать посадочный талон пассажира " + m_selectedPassengerName + "?");
    if (reply != QMessageBox::Yes) return;
    QSqlQuery query(DBManager::instance().database());
    query.prepare("DELETE FROM boarding_passes WHERE ticket_id = :ticketId");
    query.bindValue(":ticketId", m_selectedTicketId);
    if (!query.exec()) {
        QMessageBox::warning(this, "Ошибка БД", formatDbError(query.lastError().databaseText()));
        return;
    }
    loadPassengers();
}
void CheckInWindow::onPrintBoardingPass() {
    if (m_selectedTicketId <= 0 || !m_isCheckedIn) return;
    double totalKg = 0.0;
    for (int i = 0; i < m_baggageModel->rowCount(); ++i) {
        totalKg += m_baggageModel->item(i, 2)->text().toDouble();
    }
    BoardingPassData data;
    data.ticketNumber = m_selectedTicketNumber;
    data.passengerName = m_selectedPassengerName;
    data.passportNumber = m_selectedPassport;
    data.flightNumber = m_selectedFlightNumber;
    data.depIata = m_selectedDepIata;
    data.depCity = m_selectedDepCity;
    data.arrIata = m_selectedArrIata;
    data.arrCity = m_selectedArrCity;
    data.depDate = m_selectedDepDate;
    data.depTime = m_selectedDepTime;
    data.gate = m_selectedGate;
    data.seatNo = m_selectedSeatNo;
    data.fareCondition = m_selectedFareClass;
    data.baggagePieces = m_baggageModel->rowCount();
    data.totalBaggageKg = totalKg;
    QString err;
    if (!PDFGenerator::generateAndOpenBoardingPass(data, &err)) {
        QMessageBox::warning(this, "Печать PDF", err);
    }
}
void CheckInWindow::loadBaggageForTicket(int ticketId) {
    m_baggageModel->removeRows(0, m_baggageModel->rowCount());
    double totalWeight = 0.0;
    if (ticketId > 0) {
        QSqlQuery query(DBManager::instance().database());
        query.prepare("SELECT id, baggage_tag, weight_kg, status FROM baggage WHERE ticket_id = :ticketId ORDER BY id ASC");
        query.bindValue(":ticketId", ticketId);
        if (query.exec()) {
            while (query.next()) {
                int id = query.value(0).toInt();
                QString tag = query.value(1).toString();
                double w = query.value(2).toDouble();
                QString status = query.value(3).toString();
                totalWeight += w;
                auto* idItem = new QStandardItem(QString::number(id));
                idItem->setData(id, Qt::UserRole);
                m_baggageModel->appendRow({
                idItem,
                new QStandardItem(tag),
                new QStandardItem(QString::number(w, 'f', 2)),
                new QStandardItem(status)
                    });
            }
        }
    }
    ui.lblTotalBaggage->setText(QString("Мест: %1 | Вес: %2 кг")
        .arg(m_baggageModel->rowCount())
        .arg(QString::number(totalWeight, 'f', 1)));
}
void CheckInWindow::onAddBaggage() {
    if (m_selectedTicketId <= 0) return;
    double weight = ui.spinBaggageWeight->value();
    // Генерация уникальной бирки: MSQ + 6 цифр
    QString tag = QString("%1%2")
        .arg(DBManager::instance().getBaseAirport())
        .arg(QRandomGenerator::global()->bounded(100000, 999999));
    QSqlQuery query(DBManager::instance().database());
    query.prepare(R"(
INSERT INTO baggage (ticket_id, baggage_tag, weight_kg, status)
VALUES (:ticketId, :tag, :weight, 'checked_in')
)");
    query.bindValue(":ticketId", m_selectedTicketId);
    query.bindValue(":tag", tag);
    query.bindValue(":weight", weight);
    if (!query.exec()) {
        QMessageBox::warning(this, "Ошибка добавления багажа", formatDbError(query.lastError().databaseText()));
        return;
    }
    loadBaggageForTicket(m_selectedTicketId);
}
void CheckInWindow::onRemoveBaggage() {
    auto indexes = ui.tblBaggage->selectionModel()->selectedRows();
    if (indexes.isEmpty()) return;
    int baggageId = m_baggageModel->item(indexes.first().row(), 0)->data(Qt::UserRole).toInt();
    QSqlQuery query(DBManager::instance().database());
    query.prepare("DELETE FROM baggage WHERE id = :id");
    query.bindValue(":id", baggageId);
    if (!query.exec()) {
        QMessageBox::warning(this, "Ошибка удаления багажа", formatDbError(query.lastError().databaseText()));
        return;
    }
    loadBaggageForTicket(m_selectedTicketId);
}
void CheckInWindow::updateActionPanelState() {
    bool hasPassenger = (m_selectedTicketId > 0);
    if (!hasPassenger) {
        ui.lblPassengerName->setText("—");
        ui.lblPassport->setText("—");
        ui.lblFareClass->setText("—");
        ui.lblRegStatus->setText("Не зарегистрирован");
        ui.cmbSeat->clear();
        m_baggageModel->removeRows(0, m_baggageModel->rowCount());
        ui.lblTotalBaggage->setText("Мест: 0 | Вес: 0.0 кг");
    }
    ui.cmbSeat->setEnabled(hasPassenger && !m_isCheckedIn);
    ui.btnAutoSeat->setEnabled(hasPassenger && !m_isCheckedIn);
    ui.btnIssueBP->setEnabled(hasPassenger && !m_isCheckedIn);
    ui.btnPrintBP->setEnabled(hasPassenger && m_isCheckedIn);
    ui.btnCancelBP->setEnabled(hasPassenger && m_isCheckedIn);
    ui.spinBaggageWeight->setEnabled(hasPassenger);
    ui.btnAddBaggage->setEnabled(hasPassenger);
    ui.btnRemoveBaggage->setEnabled(hasPassenger);
}