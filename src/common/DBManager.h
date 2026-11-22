#pragma once
#include <QSqlDatabase>
#include <QString>
#include "Session.h"

class DBManager {
public:
    static DBManager& instance();

    bool connectFromConfig(const QString& configPath = "config.ini");
    bool connect(const QString& host, int port, const QString& dbName,
        const QString& user, const QString& password);
    void disconnect();
    bool isConnected() const;
    QSqlDatabase database() const;
    QString lastError() const;

    UserSession authenticate(const QString& login, const QString& password);

    QString getBaseAirport() const;

private:
    DBManager() = default;
    ~DBManager();
    DBManager(const DBManager&) = delete;
    DBManager& operator=(const DBManager&) = delete;

    QSqlDatabase m_db;
    QString m_lastError;
    QString m_baseAirport;
};