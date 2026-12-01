#include <QShortcut>
#include <QKeySequence>
#include "AdminWindow.h"

AdminWindow::AdminWindow(const UserSession& session, QWidget *parent)
	: QMainWindow(parent), m_session(session) {
	ui.setupUi(this);

	this->showMaximized();

	setWindowTitle("АРМ Администратора — " + m_session.fullName);
	statusBar()->showMessage("Активная смена: " + m_session.fullName + " | БД: Подключено");

	auto* logoutShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
	connect(logoutShortcut, &QShortcut::activated, this, [this]() {
		emit logoutRequested();
		this->close();
		});
}

AdminWindow::~AdminWindow() {}

