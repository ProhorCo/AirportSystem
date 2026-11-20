#pragma once

#include <QMainWindow>
#include "ui_GateWindow.h"

class GateWindow : public QMainWindow
{
	Q_OBJECT

public:
	GateWindow(QWidget *parent = nullptr);
	~GateWindow();

private:
	Ui::GateWindowClass ui;
};

