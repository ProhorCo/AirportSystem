#include <QApplication>
#include <QMessageBox>
#include <QSqlQuery>
#include "common/DBManager.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    if (!DBManager::instance().connectFromConfig("config.ini")) {
        QMessageBox::critical(nullptr, "Ошибка подключения к БД",
            "Не удалось подключиться к MySQL:\n\n" + DBManager::instance().lastError());
        return -1;
    }

    QSqlQuery query(DBManager::instance().database());
    QStringList rolesList;
    if (query.exec("SELECT name FROM Roles")) {
        while (query.next()) {
            rolesList << query.value(0).toString();
        }
    }

    QMessageBox::information(nullptr, "Успех!",
        "Подключение к базе airport_management установлено!\n\n"
        "Роли из таблицы Roles: " + rolesList.join(", "));

    return 0;
}