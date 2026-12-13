#include <QShortcut>
#include <QKeySequence>
#include "CheckInWindow.h"

CheckInWindow::CheckInWindow(const UserSession& session, QWidget *parent)
	: QMainWindow(parent), m_session(session) {
	ui.setupUi(this);
	this->showMaximized();

	setWindowTitle("Стойка регистрации — " + m_session.fullName);
	statusBar()->showMessage("Активная смена: " + m_session.fullName + " | БД: Подключено");

	auto* logoutShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
	connect(logoutShortcut, &QShortcut::activated, this, [this]() {
		emit logoutRequested();
		this->close();
		});
}

CheckInWindow::~CheckInWindow()
{}

