#pragma once

#include <QMainWindow>
#include <QStandardItemModel>
#include <QSortFilterProxyModel>
#include <QSet>
#include "ui_CheckInWindow.h"
#include "common/Session.h"

class CheckInWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit CheckInWindow(const UserSession& session, QWidget* parent = nullptr);
    ~CheckInWindow();

signals:
    void logoutRequested();

private slots:
    void loadFlights();
    void onFlightSelected();
    void loadPassengers();
    void onPassengerSelected();

    void onAutoSeatClicked();
    void onIssueBoardingPass();
    void onCancelBoardingPass();
    void onPrintBoardingPass();

    void onAddBaggage();
    void onRemoveBaggage();

private:
    void setupModels();
    void setupConnections();
    void populateAvailableSeats(const QString& fareCondition, const QString& currentSeat = QString());
    void loadBaggageForTicket(int ticketId);
    void updateActionPanelState();
    QString formatDbError(const QString& rawError) const;

    Ui::CheckInWindowClass ui;
    UserSession m_session;

    QStandardItemModel* m_flightsModel = nullptr;
    QSortFilterProxyModel* m_flightsProxy = nullptr;

    QStandardItemModel* m_passengersModel = nullptr;
    QSortFilterProxyModel* m_passengersProxy = nullptr;

    QStandardItemModel* m_baggageModel = nullptr;

    // Данные текущего выбранного рейса
    int m_selectedInstanceId = -1;
    QString m_selectedFlightNumber;
    QString m_selectedDepDate;
    QString m_selectedDepTime;
    QString m_selectedDepIata;
    QString m_selectedDepCity;
    QString m_selectedArrIata;
    QString m_selectedArrCity;
    QString m_selectedGate;
    int m_totalRows = 0;
    int m_businessRows = 0;
    int m_seatsPerRow = 6;

    // Данные текущего выбранного пассажира
    int m_selectedTicketId = -1;
    QString m_selectedTicketNumber;
    QString m_selectedPassengerName;
    QString m_selectedPassport;
    QString m_selectedFareClass;
    QString m_selectedSeatNo;
    bool m_isCheckedIn = false;
};