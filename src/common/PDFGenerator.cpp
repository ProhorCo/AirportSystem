#include "PDFGenerator.h"
#include <QStandardPaths>
#include <QDir>
#include <QPdfWriter>
#include <QTextDocument>
#include <QPageSize>
#include <QDesktopServices>
#include <QUrl>
#include <QAbstractTextDocumentLayout>

bool PDFGenerator::generateAndOpenBoardingPass(const BoardingPassData& data, QString* errorOut) {
    QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QString filePath = QDir(tempDir).filePath(QString("BoardingPass_%1.pdf").arg(data.ticketNumber));

    QPdfWriter writer(filePath);
    writer.setPageSize(QPageSize(QPageSize::A5));
    writer.setPageOrientation(QPageLayout::Landscape);
    writer.setPageMargins(QMarginsF(8, 8, 8, 8), QPageLayout::Millimeter);
    writer.setResolution(300);

    QString gateStr = data.gate.isEmpty() ? "—" : data.gate.toHtmlEscaped();

    QString html = QString(R"(
        <html>
        <head>
        <style>
            body { font-family: 'Segoe UI', Arial, sans-serif; color: #0F172A; margin: 0; padding: 0; }
            .outer { width: 100%; border-collapse: collapse; border: 2px solid #0284C7; }
            .main-part { width: 70%; vertical-align: top; border-right: 2px dashed #64748B; padding: 0; }
            .stub-part { width: 30%; vertical-align: top; padding: 0; }

            .inner { width: 100%; border-collapse: collapse; }
            .inner td { padding: 10px 14px; border-bottom: 1px solid #CBD5E1; vertical-align: top; }
            .stub-inner { width: 100%; border-collapse: collapse; }
            .stub-inner td { padding: 8px 12px; border-bottom: 1px solid #CBD5E1; vertical-align: top; }

            .hdr-title { font-size: 13pt; font-weight: bold; color: #FFFFFF; }
            .hdr-sub { font-size: 8.5pt; color: #E0F2FE; margin-top: 2px; }

            .lbl { font-size: 7.5pt; color: #475569; text-transform: uppercase; font-weight: bold; }
            .val { font-size: 12pt; font-weight: bold; color: #0F172A; margin-top: 2px; }
            .val-sm { font-size: 10.5pt; font-weight: bold; color: #0F172A; margin-top: 2px; }
            .route { font-size: 13.5pt; font-weight: bold; color: #0284C7; margin-top: 2px; }
            .big-code { font-size: 20pt; font-weight: bold; color: #0284C7; margin-top: 2px; }
        </style>
        </head>
        <body>
        <table class="outer" bgcolor="#FFFFFF">
            <tr>
                <!-- ОСНОВНАЯ ЧАСТЬ ТАЛОНА -->
                <td class="main-part" bgcolor="#FFFFFF">
                    <table class="inner">
                        <tr>
                            <td colspan="3" bgcolor="#0284C7" style="border-bottom: none; padding: 12px 14px;">
                                <div class="hdr-title">ПОСАДОЧНЫЙ ТАЛОН / BOARDING PASS</div>
                                <div class="hdr-sub">Электронный билет № %1 &nbsp;|&nbsp; Класс: %2</div>
                            </td>
                        </tr>
                        <tr>
                            <td colspan="2" bgcolor="#FFFFFF">
                                <div class="lbl">Пассажир / Passenger</div>
                                <div class="val">%3</div>
                            </td>
                            <td bgcolor="#FFFFFF">
                                <div class="lbl">Документ / Passport</div>
                                <div class="val">%4</div>
                            </td>
                        </tr>
                        <tr>
                            <td colspan="2" bgcolor="#FFFFFF">
                                <div class="lbl">Маршрут / Route</div>
                                <div class="route">%5 (%6) &rarr; %7 (%8)</div>
                            </td>
                            <td bgcolor="#FFFFFF">
                                <div class="lbl">Рейс / Flight</div>
                                <div class="val">%9</div>
                            </td>
                        </tr>
                        <tr>
                            <td bgcolor="#FFFFFF">
                                <div class="lbl">Дата вылета / Date</div>
                                <div class="val">%10</div>
                            </td>
                            <td bgcolor="#FFFFFF">
                                <div class="lbl">Время / Departure</div>
                                <div class="val">%11</div>
                            </td>
                            <td bgcolor="#FFFFFF">
                                <div class="lbl">Багаж / Baggage</div>
                                <div class="val">%12 шт. / %13 кг</div>
                            </td>
                        </tr>
                        <tr>
                            <td bgcolor="#F0F9FF" style="border-bottom: none; border-right: 1px solid #BAE6FD;">
                                <div class="lbl">Выход / Gate</div>
                                <div class="big-code">%14</div>
                            </td>
                            <td colspan="2" bgcolor="#F0F9FF" style="border-bottom: none;">
                                <div class="lbl">Место в салоне / Seat</div>
                                <div class="big-code">%15</div>
                            </td>
                        </tr>
                    </table>
                </td>

                <!-- ОТРЫВНОЙ КОРЕШОК -->
                <td class="stub-part" bgcolor="#F8FAFC">
                    <table class="stub-inner">
                        <tr>
                            <td colspan="2" bgcolor="#0284C7" style="border-bottom: none; padding: 12px 12px;">
                                <div class="hdr-title">КОНТРОЛЬ</div>
                                <div class="hdr-sub">GATE STUB</div>
                            </td>
                        </tr>
                        <tr>
                            <td colspan="2" bgcolor="#F8FAFC">
                                <div class="lbl">Пассажир</div>
                                <div class="val-sm">%3</div>
                            </td>
                        </tr>
                        <tr>
                            <td bgcolor="#F8FAFC">
                                <div class="lbl">Рейс</div>
                                <div class="val-sm">%9</div>
                            </td>
                            <td bgcolor="#F8FAFC">
                                <div class="lbl">Маршрут</div>
                                <div class="val-sm">%6 &rarr; %8</div>
                            </td>
                        </tr>
                        <tr>
                            <td bgcolor="#F8FAFC">
                                <div class="lbl">Дата</div>
                                <div class="val-sm">%10</div>
                            </td>
                            <td bgcolor="#F8FAFC">
                                <div class="lbl">Вылет</div>
                                <div class="val-sm">%11</div>
                            </td>
                        </tr>
                        <tr>
                            <td bgcolor="#F0F9FF" style="border-right: 1px solid #BAE6FD;">
                                <div class="lbl">Выход</div>
                                <div class="big-code" style="font-size: 16pt;">%14</div>
                            </td>
                            <td bgcolor="#F0F9FF">
                                <div class="lbl">Место</div>
                                <div class="big-code" style="font-size: 16pt;">%15</div>
                            </td>
                        </tr>
                        <tr>
                            <td colspan="2" bgcolor="#F8FAFC" style="border-bottom: none;">
                                <div class="lbl">Билет / Багаж</div>
                                <div class="val-sm" style="font-size: 9pt;">%1 &nbsp;|&nbsp; %12 шт. (%13 кг)</div>
                            </td>
                        </tr>
                    </table>
                </td>
            </tr>
        </table>
        </body>
        </html>
    )")
        .arg(data.ticketNumber.toHtmlEscaped(),      // %1
            data.fareCondition.toHtmlEscaped(),     // %2
            data.passengerName.toHtmlEscaped(),     // %3
            data.passportNumber.toHtmlEscaped(),    // %4
            data.depCity.toHtmlEscaped(),           // %5
            data.depIata.toHtmlEscaped(),           // %6
            data.arrCity.toHtmlEscaped(),           // %7
            data.arrIata.toHtmlEscaped(),           // %8
            data.flightNumber.toHtmlEscaped(),      // %9
            data.depDate.toHtmlEscaped(),           // %10
            data.depTime.toHtmlEscaped())           // %11
        .arg(data.baggagePieces)                     // %12
        .arg(QString::number(data.totalBaggageKg, 'f', 1)) // %13
        .arg(gateStr,                                // %14
            data.seatNo.toHtmlEscaped());           // %15

    QTextDocument doc;
    doc.documentLayout()->setPaintDevice(&writer);
    doc.setPageSize(writer.pageLayout().paintRectPixels(writer.resolution()).size());
    doc.setHtml(html);
    doc.print(&writer);

    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(filePath))) {
        if (errorOut) *errorOut = "PDF сохранён в " + filePath + ", но не удалось открыть программу просмотра.";
        return false;
    }
    return true;
}