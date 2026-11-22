#include <QApplication>
#include <QMessageBox>
#include <QSqlQuery>
#include "common/DBManager.h"
#include "login/LoginWindow.h"
#include "admin/AdminWindow.h"
#include "board/BoardWindow.h"
#include "cashier/CashierWindow.h"
#include "checkin/CheckInWindow.h"
#include "gate/GateWindow.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    if (!DBManager::instance().connectFromConfig("config.ini")) {
        QMessageBox::critical(nullptr, "Ошибка БД",
            "Не удалось подключиться к MySQL:\n\n" + DBManager::instance().lastError());
        return -1;
    }

    while (true) {
        LoginWindow loginWindow;
        if (loginWindow.exec() != QDialog::Accepted) {
            break;
        }

        UserSession session = loginWindow.getSession();
        bool isLogout = false;
        std::unique_ptr<QWidget> mainWindow;

        if (session.roleName == "board") {
            auto win = std::make_unique<BoardWindow>(session);
            QObject::connect(win.get(), &BoardWindow::logoutRequested, [&]() { isLogout = true; });
            mainWindow = std::move(win);
        }
        else if (session.roleName == "cashier") {
            auto win = std::make_unique<CashierWindow>(session);
            QObject::connect(win.get(), &CashierWindow::logoutRequested, [&]() { isLogout = true; });
            mainWindow = std::move(win);
        }
        else if (session.roleName == "checkin") {
            auto win = std::make_unique<CheckInWindow>(session);
            QObject::connect(win.get(), &CheckInWindow::logoutRequested, [&]() { isLogout = true; });
            mainWindow = std::move(win);
        }
        else if (session.roleName == "gate") {
            auto win = std::make_unique<GateWindow>(session);
            QObject::connect(win.get(), &GateWindow::logoutRequested, [&]() { isLogout = true; });
            mainWindow = std::move(win);
        }
        else if (session.roleName == "admin") {
            auto win = std::make_unique<AdminWindow>(session);
            QObject::connect(win.get(), &AdminWindow::logoutRequested, [&]() { isLogout = true; });
            mainWindow = std::move(win);
        }
        else {
            QMessageBox::warning(nullptr, "Ошибка доступа", "Неизвестная роль: " + session.roleName);
            continue;
        }

        mainWindow->show();
        app.exec();

        if (!isLogout) {
            break;
        }
    }
}