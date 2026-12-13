#pragma once

#include <QString>

struct BoardingPassData {
    QString ticketNumber;
    QString passengerName;
    QString passportNumber;
    QString flightNumber;
    QString depIata;
    QString depCity;
    QString arrIata;
    QString arrCity;
    QString depDate;
    QString depTime;
    QString gate;
    QString seatNo;
    QString fareCondition;
    int baggagePieces = 0;
    double totalBaggageKg = 0.0;
};

class PDFGenerator {
public:
    static bool generateAndOpenBoardingPass(const BoardingPassData& data, QString* errorOut = nullptr);
};