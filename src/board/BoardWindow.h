#pragma once

#include <QWidget>
#include "ui_BoardWindow.h"

class BoardWindow : public QWidget
{
	Q_OBJECT

public:
	BoardWindow(QWidget *parent = nullptr);
	~BoardWindow();

private:
	Ui::BoardWindowClass ui;
};

