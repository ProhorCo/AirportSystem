#include <QApplication>
#include <QMessageBox>
#include <QSqlDatabase>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    QStringList drivers = QSqlDatabase::drivers();
    bool hasMysql = drivers.contains("QMYSQL");

    QString msg = "Проект успешно собран!\n\n";
    msg += "Доступные драйверы БД: " + drivers.join(", ") + "\n";
    msg += (hasMysql ? "Драйвер QMYSQL найден!" : "Драйвер QMYSQL НЕ найден!");

    QMessageBox::information(nullptr, "Тест окружения", msg);
    return 0;
}