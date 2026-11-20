#pragma once

#include <QMainWindow>
#include "ui_ChekInWindow.h"

class ChekInWindow : public QMainWindow
{
	Q_OBJECT

public:
	ChekInWindow(QWidget *parent = nullptr);
	~ChekInWindow();

private:
	Ui::ChekInWindowClass ui;
};

