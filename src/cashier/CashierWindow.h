#pragma once

#include <QMainWindow>
#include "ui_CashierWindow.h"

class CashierWindow : public QMainWindow
{
	Q_OBJECT

public:
	CashierWindow(QWidget *parent = nullptr);
	~CashierWindow();

private:
	Ui::CashierWindowClass ui;
};

