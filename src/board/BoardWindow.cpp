#include <QShortcut>
#include <QKeySequence>
#include "BoardWindow.h"

BoardWindow::BoardWindow(const UserSession& session, QWidget *parent)
	: QWidget(parent), m_session(session) {
	ui.setupUi(this);

	setWindowTitle("Информационное табло — " + m_session.fullName);

	auto* logoutShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
	connect(logoutShortcut, &QShortcut::activated, this, [this]() {
		emit logoutRequested();
		this->close();
		});
}

BoardWindow::~BoardWindow() {}

