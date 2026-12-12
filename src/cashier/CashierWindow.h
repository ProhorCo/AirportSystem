#pragma once

#include <QMainWindow>
#include <QSqlQueryModel>
#include "ui_CashierWindow.h"
#include "common/Session.h"

class CashierWindow : public QMainWindow {
    Q_OBJECT

public:
    CashierWindow(const UserSession& session, QWidget* parent = nullptr);
    ~CashierWindow();

signals:
    void logoutRequested();

private slots:
    // tab 1
    void loadFlights();
    void resetFlightFilters();
    void onFlightSelected(const QModelIndex& current, const QModelIndex& previous);
    void updateDefaultPrice();
    void findPassengerByPassport();
    void clearPassengerForm();
    void onBookTicketClicked();
    void onSellTicketClicked();

    // tab 2
    void loadTickets();
    void resetTicketFilters();
    void onTicketSelected(const QModelIndex& current, const QModelIndex& previous);
    void onPayTicketClicked();
    void onRefundTicketClicked();

private:
    void setupTables();
    void setupConnections();
    void processTicketSale(const QString& targetStatus);
    QString generateTicketNumber() const;
    QString fixMysqlError(const QString& rawError) const;

    Ui::CashierWindowClass ui;
    UserSession m_session;

    QSqlQueryModel* m_flightsModel = nullptr;
    QSqlQueryModel* m_ticketsModel = nullptr;

    int m_selectedFlightInstanceId = -1;
    int m_currentPassengerId = -1;

    int m_selectedTicketId = -1;
    QString m_selectedTicketStatus;
    bool m_selectedTicketHasBoarded = false;
    bool m_selectedTicketHasBp = false;

    double m_selectedFlightBasePrice = 0.0;
    double m_calculatedTicketPrice = 0.0;
};