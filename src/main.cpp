#include <QApplication>
#include <QMessageBox>
#include <QSqlQuery>
#include "common/DBManager.h"
#include "login/LoginWindow.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    if (!DBManager::instance().connectFromConfig("config.ini")) {
        QMessageBox::critical(nullptr, "Ошибка БД",
            "Не удалось подключиться к MySQL:\n\n" + DBManager::instance().lastError());
        return -1;
    }

    LoginWindow loginWindow;
    if (loginWindow.exec() == QDialog::Accepted) {
        UserSession session = loginWindow.getSession();
        QMessageBox::information(nullptr, "Успех",
            QString("Вошёл: %1\nРоль: %2").arg(session.fullName, session.roleName));
    }
}