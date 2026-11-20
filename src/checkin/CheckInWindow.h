#pragma once

#include <QMainWindow>
#include "ui_CheckInWindow.h"

class CheckInWindow : public QMainWindow
{
	Q_OBJECT

public:
	CheckInWindow(QWidget *parent = nullptr);
	~CheckInWindow();

private:
	Ui::CheckInWindowClass ui;
};

