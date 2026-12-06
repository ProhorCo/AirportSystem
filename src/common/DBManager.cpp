#include "DBManager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QCryptographicHash>
#include <QSettings>
#include <QFile>
#include <QCoreApplication>
#include <QDir>

DBManager& DBManager::instance() {
    static DBManager inst;
    return inst;
}

DBManager::~DBManager() {
    disconnect();
}

bool DBManager::connectFromConfig(const QString& configFileName) {
    QString fullPath = QDir(QCoreApplication::applicationDirPath()).filePath(configFileName);

    if (!QFile::exists(fullPath)) {
        m_lastError = "Файл конфигурации не найден по пути:\n" + fullPath;
        return false;
    }

    QSettings settings(fullPath, QSettings::IniFormat);
    settings.beginGroup("Database");
    QString host = settings.value("host", "127.0.0.1").toString();
    int port = settings.value("port", 3306).toInt();
    QString dbName = settings.value("name", "airport_management").toString();
    QString user = settings.value("user", "root").toString();
    QString password = settings.value("password", "").toString();
    settings.endGroup();

    settings.beginGroup("Airport");
    m_baseAirport = settings.value("base_iata", "MSQ").toString().trimmed().toUpper();
    settings.endGroup();

    return connect(host, port, dbName, user, password);
}

bool DBManager::connect(const QString& host, int port, const QString& dbName,
    const QString& user, const QString& password) {
    if (QSqlDatabase::contains("airport_conn")) {
        m_db = QSqlDatabase::database("airport_conn");
    }
    else {
        m_db = QSqlDatabase::addDatabase("QMYSQL", "airport_conn");
    }

    m_db.setHostName(host);
    m_db.setPort(port);
    m_db.setDatabaseName(dbName);
    m_db.setUserName(user);
    m_db.setPassword(password);
    m_db.setConnectOptions("MYSQL_OPT_CHARSET_NAME=utf8mb4");

    if (!m_db.open()) {
        m_lastError = m_db.lastError().text();
        return false;
    }
    return true;
}

void DBManager::disconnect() {
    if (m_db.isOpen()) {
        m_db.close();
    }
}

bool DBManager::isConnected() const {
    return m_db.isOpen();
}

QSqlDatabase DBManager::database() const {
    return m_db;
}

QString DBManager::lastError() const {
    return m_lastError;
}

UserSession DBManager::authenticate(const QString& login, const QString& password) {
    UserSession session;
    if (!isConnected()) {
        m_lastError = "Нет подключения к базе данных.";
        return session;
    }

    QByteArray hashBytes = QCryptographicHash::hash(password.toUtf8(), QCryptographicHash::Sha256);
    QString passwordHash = QString::fromLatin1(hashBytes.toHex()).toLower();

    QSqlQuery query(m_db);
    query.prepare(R"(
        SELECT e.id, CONCAT(e.first_name, ' ', e.last_name) AS full_name, r.name AS role_name
        FROM employees e
        JOIN roles r ON e.role_id = r.id
        WHERE e.username = :login 
          AND e.password_hash = :pass_hash 
          AND e.is_active = 1
        LIMIT 1
    )");
    query.bindValue(":login", login);
    query.bindValue(":pass_hash", passwordHash);

    if (query.exec()) {
        if (query.next()) {
            session.employeeId = query.value("id").toInt();
            session.fullName = query.value("full_name").toString();
            session.roleName = query.value("role_name").toString();
        }
        else {
            m_lastError = "Неверный логин или пароль (либо учетная запись отключена).";
        }
    }
    else {
        m_lastError = "Ошибка выполнения запроса: " + query.lastError().text();
    }

    return session;
}

QString DBManager::getBaseAirport() const {
    return m_baseAirport;
}