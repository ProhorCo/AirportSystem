#include "CashierWindow.h"
#include "common/DBManager.h"

#include <QShortcut>
#include <QKeySequence>
#include <QSqlQuery>
#include <QSqlError>
#include <QMessageBox>
#include <QDate>
#include <QDateTime>
#include <QRandomGenerator>
#include <QHeaderView>

CashierWindow::CashierWindow(const UserSession& session, QWidget* parent)
    : QMainWindow(parent), m_session(session) {
    ui.setupUi(this);
    this->showMaximized();

    setWindowTitle("АРМ Кассира — " + m_session.fullName);
    statusBar()->showMessage("Активная смена: " + m_session.fullName + " | БД: Подключено");

    auto* logoutShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(logoutShortcut, &QShortcut::activated, this, [this]() {
        emit logoutRequested();
        this->close();
        });

    ui.flightDateEdit->setDate(QDate::currentDate());
    ui.birthDateEdit->setDate(QDate(1990, 1, 1));
    ui.payTicketButton->setEnabled(false);
    ui.refundTicketButton->setEnabled(false);
    updateDefaultPrice();

    setupTables();
    setupConnections();

    loadFlights();
    loadTickets();
}

CashierWindow::~CashierWindow() {}

void CashierWindow::setupTables() {
    m_flightsModel = new QSqlQueryModel(this);
    ui.flightsTableView->setModel(m_flightsModel);
    ui.flightsTableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui.flightsTableView->setSelectionMode(QAbstractItemView::SingleSelection);
    ui.flightsTableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui.flightsTableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui.flightsTableView->verticalHeader()->setVisible(false);

    m_ticketsModel = new QSqlQueryModel(this);
    ui.ticketsTableView->setModel(m_ticketsModel);
    ui.ticketsTableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui.ticketsTableView->setSelectionMode(QAbstractItemView::SingleSelection);
    ui.ticketsTableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui.ticketsTableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui.ticketsTableView->verticalHeader()->setVisible(false);
}

void CashierWindow::setupConnections() {
    // tab 1
    connect(ui.flightSearchEdit, &QLineEdit::textChanged, this, &CashierWindow::loadFlights);
    connect(ui.flightDateEdit, &QDateEdit::dateChanged, this, &CashierWindow::loadFlights);
    connect(ui.useDateCheckBox, &QCheckBox::toggled, this, [this](bool checked) {
        ui.flightDateEdit->setEnabled(checked);
        loadFlights();
        });
    connect(ui.resetFlightFilterButton, &QPushButton::clicked, this, &CashierWindow::resetFlightFilters);

    connect(ui.flightsTableView->selectionModel(), &QItemSelectionModel::currentRowChanged,
        this, &CashierWindow::onFlightSelected);
    connect(ui.fareComboBox, &QComboBox::currentTextChanged, this, &CashierWindow::updateDefaultPrice);

    connect(ui.findPassengerButton, &QPushButton::clicked, this, &CashierWindow::findPassengerByPassport);
    connect(ui.passportEdit, &QLineEdit::returnPressed, this, &CashierWindow::findPassengerByPassport);
    connect(ui.clearPassengerButton, &QPushButton::clicked, this, &CashierWindow::clearPassengerForm);
    connect(ui.bookTicketButton, &QPushButton::clicked, this, &CashierWindow::onBookTicketClicked);
    connect(ui.sellTicketButton, &QPushButton::clicked, this, &CashierWindow::onSellTicketClicked);

    // tab 2
    connect(ui.searchTicketsButton, &QPushButton::clicked, this, &CashierWindow::loadTickets);
    connect(ui.ticketSearchEdit, &QLineEdit::returnPressed, this, &CashierWindow::loadTickets);
    connect(ui.ticketStatusComboBox, &QComboBox::currentTextChanged, this, &CashierWindow::loadTickets);
    connect(ui.resetTicketSearchButton, &QPushButton::clicked, this, &CashierWindow::resetTicketFilters);

    connect(ui.ticketsTableView->selectionModel(), &QItemSelectionModel::currentRowChanged,
        this, &CashierWindow::onTicketSelected);
    connect(ui.payTicketButton, &QPushButton::clicked, this, &CashierWindow::onPayTicketClicked);
    connect(ui.refundTicketButton, &QPushButton::clicked, this, &CashierWindow::onRefundTicketClicked);
}

void CashierWindow::loadFlights() {
    QSqlDatabase db = DBManager::instance().database();
    QSqlQuery query(db);

    QString sql = R"(
        SELECT
            v.instance_id,
            fi.base_price,
            v.flight_number AS 'Рейс',
            CONCAT(v.dep_iata, ' (', v.dep_city, ') -> ', v.arr_iata, ' (', v.arr_city, ')') AS 'Маршрут',
            DATE_FORMAT(v.dep_date, '%d.%m.%Y') AS 'Дата',
            TIME_FORMAT(f.scheduled_dep_time, '%H:%i') AS 'Вылет',
            CASE v.status
                WHEN 'scheduled' THEN 'По расписанию'
                WHEN 'check_in'  THEN 'Регистрация'
                WHEN 'boarding'  THEN 'Посадка'
                WHEN 'delayed'   THEN 'Задержан'
                ELSE v.status
            END AS 'Статус',
            v.available_seats AS 'Свободно мест'
        FROM v_flight_load v
        JOIN flights_instances fi ON v.instance_id = fi.id
        JOIN flights f ON fi.flight_id = f.id
        WHERE v.status IN ('scheduled', 'check_in', 'boarding', 'delayed')
          AND v.available_seats > 0
    )";

    if (ui.useDateCheckBox->isChecked()) {
        sql += " AND v.dep_date = :dep_date";
    }

    QString search = ui.flightSearchEdit->text().trimmed();
    if (!search.isEmpty()) {
        sql += R"( AND (v.flight_number LIKE :search
                     OR v.dep_iata LIKE :search
                     OR v.arr_iata LIKE :search
                     OR v.dep_city LIKE :search
                     OR v.arr_city LIKE :search) )";
    }

    sql += " ORDER BY v.dep_date ASC, f.scheduled_dep_time ASC";

    query.prepare(sql);
    if (ui.useDateCheckBox->isChecked()) {
        query.bindValue(":dep_date", ui.flightDateEdit->date().toString("yyyy-MM-dd"));
    }
    if (!search.isEmpty()) {
        query.bindValue(":search", "%" + search + "%");
    }

    if (!query.exec()) {
        QMessageBox::critical(this, "Ошибка БД", "Не удалось загрузить рейсы:\n" + fixMysqlError(query.lastError().databaseText()));
        return;
    }

    m_flightsModel->setQuery(std::move(query));
    ui.flightsTableView->setColumnHidden(0, true);
    ui.flightsTableView->setColumnHidden(1, true);

    m_selectedFlightInstanceId = -1;
    m_selectedFlightBasePrice = 0.0;
    ui.selectedFlightLabel->setText("Не выбран");
    updateDefaultPrice();
}

void CashierWindow::resetFlightFilters() {
    ui.flightSearchEdit->clear();
    ui.useDateCheckBox->setChecked(true);
    ui.flightDateEdit->setDate(QDate::currentDate());
    loadFlights();
}

void CashierWindow::onFlightSelected(const QModelIndex& current, const QModelIndex& previous) {
    Q_UNUSED(previous);
    if (!current.isValid()) {
        m_selectedFlightInstanceId = -1;
        m_selectedFlightBasePrice = 0.0;
        ui.selectedFlightLabel->setText("Не выбран");
        updateDefaultPrice();
        return;
    }

    int row = current.row();
    m_selectedFlightInstanceId = m_flightsModel->index(row, 0).data().toInt();
    m_selectedFlightBasePrice = m_flightsModel->index(row, 1).data().toDouble();
    QString flightNum = m_flightsModel->index(row, 2).data().toString();
    QString route = m_flightsModel->index(row, 3).data().toString();
    QString date = m_flightsModel->index(row, 4).data().toString();

    ui.selectedFlightLabel->setText(QString("%1 | %2 (%3)").arg(flightNum, route, date));
    updateDefaultPrice();
}

void CashierWindow::updateDefaultPrice() {
    if (m_selectedFlightInstanceId <= 0 || m_selectedFlightBasePrice <= 0.0) {
        m_calculatedTicketPrice = 0.0;
        ui.priceLabel->setText("—");
        return;
    }

    double multiplier = (ui.fareComboBox->currentText() == "Business") ? 2.5 : 1.0;
    m_calculatedTicketPrice = m_selectedFlightBasePrice * multiplier;
    ui.priceLabel->setText(QString::number(m_calculatedTicketPrice, 'f', 2) + " BYN");
}

void CashierWindow::findPassengerByPassport() {
    QString passport = ui.passportEdit->text().trimmed();
    if (passport.isEmpty()) {
        QMessageBox::information(this, "Поиск пассажира", "Введите серию и номер паспорта.");
        return;
    }

    QSqlQuery query(DBManager::instance().database());
    query.prepare("SELECT id, first_name, last_name, birth_date, phone, email FROM passengers WHERE passport_number = :passport");
    query.bindValue(":passport", passport);

    if (!query.exec()) {
        QMessageBox::critical(this, "Ошибка БД", fixMysqlError(query.lastError().databaseText()));
        return;
    }

    if (query.next()) {
        m_currentPassengerId = query.value("id").toInt();
        ui.firstNameEdit->setText(query.value("first_name").toString());
        ui.lastNameEdit->setText(query.value("last_name").toString());
        ui.birthDateEdit->setDate(query.value("birth_date").toDate());
        ui.phoneEdit->setText(query.value("phone").toString());
        ui.emailEdit->setText(query.value("email").toString());
        statusBar()->showMessage("Пассажир найден в базе (ID: " + QString::number(m_currentPassengerId) + ")", 4000);
    }
    else {
        m_currentPassengerId = -1;
        ui.firstNameEdit->clear();
        ui.lastNameEdit->clear();
        ui.phoneEdit->clear();
        ui.emailEdit->clear();
        statusBar()->showMessage("Пассажир с таким паспортом не найден. Будет создана новая запись.", 4000);
    }
}

void CashierWindow::clearPassengerForm() {
    m_currentPassengerId = -1;
    ui.passportEdit->clear();
    ui.lastNameEdit->clear();
    ui.firstNameEdit->clear();
    ui.birthDateEdit->setDate(QDate(1990, 1, 1));
    ui.phoneEdit->clear();
    ui.emailEdit->clear();
}

void CashierWindow::onBookTicketClicked() {
    processTicketSale("booked");
}

void CashierWindow::onSellTicketClicked() {
    processTicketSale("paid");
}

void CashierWindow::processTicketSale(const QString& targetStatus) {
    if (m_selectedFlightInstanceId <= 0) {
        QMessageBox::warning(this, "Внимание", "Выберите рейс из таблицы слева.");
        return;
    }

    QString passport = ui.passportEdit->text().trimmed();
    QString lastName = ui.lastNameEdit->text().trimmed();
    QString firstName = ui.firstNameEdit->text().trimmed();

    if (passport.isEmpty() || lastName.isEmpty() || firstName.isEmpty()) {
        QMessageBox::warning(this, "Внимание", "Заполните обязательные поля: Паспорт, Фамилия и Имя.");
        return;
    }
    QSqlDatabase db = DBManager::instance().database();
    if (!db.transaction()) {
        QMessageBox::critical(this, "Ошибка", "Не удалось открыть транзакцию БД.");
        return;
    }
    QSqlQuery query(db);
    if (m_currentPassengerId == -1) {
        query.prepare("SELECT id FROM passengers WHERE passport_number = :passport");
        query.bindValue(":passport", passport);
        if (query.exec() && query.next()) {
            m_currentPassengerId = query.value(0).toInt();
        }
    }
    if (m_currentPassengerId == -1) {
        query.prepare(R"(
                    INSERT INTO passengers (passport_number, first_name, last_name, birth_date, email, phone)
                    VALUES (:passport, :first_name, :last_name, :birth_date, :email, :phone)
        )");
        query.bindValue(":passport", passport);
        query.bindValue(":first_name", firstName);
        query.bindValue(":last_name", lastName);
        query.bindValue(":birth_date", ui.birthDateEdit->date().toString("yyyy-MM-dd"));
        query.bindValue(":email", ui.emailEdit->text().trimmed().isEmpty() ? QVariant() : ui.emailEdit->text().trimmed());
        query.bindValue(":phone", ui.phoneEdit->text().trimmed().isEmpty() ? QVariant() : ui.phoneEdit->text().trimmed());
        if (!query.exec()) {
            db.rollback();
            QMessageBox::critical(this, "Ошибка сохранения пассажира", fixMysqlError(query.lastError().databaseText()));
            return;
        }
        m_currentPassengerId = query.lastInsertId().toInt();
    }
    else {
        query.prepare(R"(
                    UPDATE passengers
                    SET passport_number = :passport, first_name = :first_name, last_name = :last_name,
                       birth_date = :birth_date, email = :email, phone = :phone
                    WHERE id = :id
           )");
        query.bindValue(":passport", passport);
        query.bindValue(":first_name", firstName);
        query.bindValue(":last_name", lastName);
        query.bindValue(":birth_date", ui.birthDateEdit->date().toString("yyyy-MM-dd"));
        query.bindValue(":email", ui.emailEdit->text().trimmed().isEmpty() ? QVariant() : ui.emailEdit->text().trimmed());
        query.bindValue(":phone", ui.phoneEdit->text().trimmed().isEmpty() ? QVariant() : ui.phoneEdit->text().trimmed());
        query.bindValue(":id", m_currentPassengerId);
        if (!query.exec()) {
            db.rollback();
            QMessageBox::critical(this, "Ошибка обновления пассажира", fixMysqlError(query.lastError().databaseText()));
            return;
        }
    }
    QString ticketNum = generateTicketNumber();
    query.prepare(R"(
                   INSERT INTO tickets (flight_instance_id, passenger_id, ticket_number, booking_datetime, fare_condition, price, status)
                    VALUES (:instance_id, :passenger_id, :ticket_number, NOW(), :fare, :price, :status)
    )");
    query.bindValue(":instance_id", m_selectedFlightInstanceId);
    query.bindValue(":passenger_id", m_currentPassengerId);
    query.bindValue(":ticket_number", ticketNum);
    query.bindValue(":fare", ui.fareComboBox->currentText());
    query.bindValue(":price", m_calculatedTicketPrice);
    query.bindValue(":status", targetStatus);
    if (!query.exec()) {
        db.rollback();
        QMessageBox::warning(this, "Отказ в оформлении", fixMysqlError(query.lastError().databaseText()));
        return;
    }
    if (!db.commit()) {
        db.rollback();
        QMessageBox::critical(this, "Ошибка", "Не удалось зафиксировать транзакцию.");
        return;
    }
    QString actionText = (targetStatus == "paid") ? "Билет успешно оплачен и оформлен!" : "Бронь успешно создана!";
    QMessageBox::information(this, "Готово", QString("%1\nНомер билета: %2").arg(actionText, ticketNum));
    clearPassengerForm();
    loadFlights();
    loadTickets();
}
void CashierWindow::loadTickets() {
    QSqlDatabase db = DBManager::instance().database();
    QSqlQuery query(db);
    QString sql = R"(
                    SELECT
                    t.id,
                    t.status AS raw_status,
                    IFNULL(bp.has_boarded, 0) AS raw_boarded,
                    IF(bp.ticket_id IS NOT NULL, 1, 0) AS raw_has_bp,
                    t.ticket_number AS 'Номер билета',
                    f.flight_number AS 'Рейс',
                    DATE_FORMAT(fi.dep_date, '%d.%m.%Y') AS 'Дата',
                    CONCAT(p.last_name, ' ', p.first_name) AS 'Пассажир',
                    p.passport_number AS 'Паспорт',
                    t.fare_condition AS 'Класс',
                    t.price AS 'Цена (BYN)',
                    CASE t.status
                    WHEN 'booked'    THEN 'Забронирован'
                    WHEN 'paid'      THEN 'Оплачен'
                    WHEN 'cancelled' THEN 'Отменён'
                    WHEN 'refunded'  THEN 'Возврат'
                    ELSE t.status
                    END AS 'Статус',
                    CASE
                    WHEN bp.has_boarded = 1 THEN 'На борту'
                    WHEN bp.ticket_id IS NOT NULL THEN CONCAT('Зарег. (Место ', bp.seat_no, ')')
                    ELSE 'Не зарегистрирован'
                    END AS 'Регистрация'
                    FROM tickets t
                    JOIN passengers p ON t.passenger_id = p.id
                    JOIN flights_instances fi ON t.flight_instance_id = fi.id
                    JOIN flights f ON fi.flight_id = f.id
                    LEFT JOIN boarding_passes bp ON t.id = bp.ticket_id
                    WHERE 1=1
    )";
    QString search = ui.ticketSearchEdit->text().trimmed();
    if (!search.isEmpty()) {
        sql += R"( AND (t.ticket_number LIKE :search
                    OR p.passport_number LIKE :search
                       OR p.last_name LIKE :search) )";
    }
    QString statusFilter = ui.ticketStatusComboBox->currentText();
    if (statusFilter != "Все" && statusFilter != "All") {
        sql += " AND t.status = :status";
    }
    sql += " ORDER BY t.booking_datetime DESC";
    query.prepare(sql);
    if (!search.isEmpty()) {
        query.bindValue(":search", "%" + search + "%");
    }
    if (statusFilter != "Все" && statusFilter != "All") {
        query.bindValue(":status", statusFilter);
    }
    if (!query.exec()) {
        QMessageBox::critical(this, "Ошибка БД", "Не удалось загрузить билеты:\n" + fixMysqlError(query.lastError().databaseText()));
        return;
    }
    m_ticketsModel->setQuery(std::move(query));
    for (int col = 0; col <= 3; ++col) {
        ui.ticketsTableView->setColumnHidden(col, true);
    }
    m_selectedTicketId = -1;
    ui.ticketActionHintLabel->setText("Билет не выбран");
    ui.payTicketButton->setEnabled(false);
    ui.refundTicketButton->setEnabled(false);
}
void CashierWindow::resetTicketFilters() {
    ui.ticketSearchEdit->clear();
    ui.ticketStatusComboBox->setCurrentIndex(0);
    loadTickets();
}
void CashierWindow::onTicketSelected(const QModelIndex& current, const QModelIndex& previous) {
    Q_UNUSED(previous);
    if (!current.isValid()) {
        m_selectedTicketId = -1;
        ui.ticketActionHintLabel->setText("Билет не выбран");
        ui.payTicketButton->setEnabled(false);
        ui.refundTicketButton->setEnabled(false);
        return;
    }
    int row = current.row();
    m_selectedTicketId = m_ticketsModel->index(row, 0).data().toInt();
    m_selectedTicketStatus = m_ticketsModel->index(row, 1).data().toString();
    m_selectedTicketHasBoarded = (m_ticketsModel->index(row, 2).data().toInt() == 1);
    m_selectedTicketHasBp = (m_ticketsModel->index(row, 3).data().toInt() == 1);
    QString ticketNum = m_ticketsModel->index(row, 4).data().toString();
    QString passenger = m_ticketsModel->index(row, 7).data().toString();
    ui.ticketActionHintLabel->setText(QString("Выбран: %1 (%2)").arg(ticketNum, passenger));
    ui.payTicketButton->setEnabled(m_selectedTicketStatus == "booked");
    bool canCancelOrRefund = (m_selectedTicketStatus == "booked" || m_selectedTicketStatus == "paid") && !m_selectedTicketHasBoarded;
    ui.refundTicketButton->setEnabled(canCancelOrRefund);
}
void CashierWindow::onPayTicketClicked() {
    if (m_selectedTicketId <= 0 || m_selectedTicketStatus != "booked") return;
    QSqlQuery query(DBManager::instance().database());
    query.prepare("UPDATE tickets SET status = 'paid' WHERE id = :id AND status = 'booked'");
    query.bindValue(":id", m_selectedTicketId);
    if (!query.exec()) {
        QMessageBox::critical(this, "Ошибка оплаты", fixMysqlError(query.lastError().databaseText()));
        return;
    }
    statusBar()->showMessage("Оплата билета успешно подтверждена.", 4000);
    loadTickets();
}
void CashierWindow::onRefundTicketClicked() {
    if (m_selectedTicketId <= 0) return;
    if (m_selectedTicketHasBoarded) {
        QMessageBox::warning(this, "Отказ", "Невозможно оформить возврат: пассажир уже прошёл посадку на борт.");
        return;
    }
    QString newStatus = (m_selectedTicketStatus == "booked") ? "cancelled" : "refunded";
    QString confirmMsg = (newStatus == "cancelled")
        ? "Вы действительно хотите отменить бронирование?"
        : "Вы действительно хотите оформить возврат оплаченного билета?"
        + QString(m_selectedTicketHasBp ? "\nВнимание: регистрация на рейс будет аннулирована." : "");
    if (QMessageBox::question(this, "Подтверждение", confirmMsg) != QMessageBox::Yes) {
        return;
    }
    QSqlDatabase db = DBManager::instance().database();
    if (!db.transaction()) {
        QMessageBox::critical(this, "Ошибка", "Не удалось открыть транзакцию.");
        return;
    }
    QSqlQuery query(db);
    if (m_selectedTicketHasBp) {
        query.prepare("DELETE FROM boarding_passes WHERE ticket_id = :id AND has_boarded = FALSE");
        query.bindValue(":id", m_selectedTicketId);
        if (!query.exec()) {
            db.rollback();
            QMessageBox::critical(this, "Ошибка", "Не удалось аннулировать посадочный талон:\n" + fixMysqlError(query.lastError().databaseText()));
            return;
        }
    }
    query.prepare("UPDATE tickets SET status = :new_status WHERE id = :id");
    query.bindValue(":new_status", newStatus);
    query.bindValue(":id", m_selectedTicketId);
    if (!query.exec()) {
        db.rollback();
        QMessageBox::critical(this, "Ошибка", "Не удалось обновить статус билета:\n" + fixMysqlError(query.lastError().databaseText()));
        return;
    }
    if (!db.commit()) {
        db.rollback();
        QMessageBox::critical(this, "Ошибка", "Ошибка фиксации транзакции.");
        return;
    }
    statusBar()->showMessage(newStatus == "cancelled" ? "Бронь отменена." : "Возврат билета оформлен.", 4000);
    loadFlights();
    loadTickets();
}
QString CashierWindow::generateTicketNumber() const {
    QString datePart = QDateTime::currentDateTime().toString("yyMMddHHmm");
    int randPart = QRandomGenerator::global()->bounded(1000, 9999);
    return QString("TKT-%1-%2").arg(datePart).arg(randPart);
}
QString CashierWindow::fixMysqlError(const QString& rawError) const {
    if (rawError.contains(QChar(0x00D0)) || rawError.contains(QChar(0x00D1))) {
        return QString::fromUtf8(rawError.toLatin1());
    }
    return rawError;
}