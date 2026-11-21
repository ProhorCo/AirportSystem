#pragma once
#include <QString>

struct UserSession {
    int employeeId = -1;
    QString fullName;
    QString roleName;

    bool isValid() const {
        return employeeId > 0 && !roleName.isEmpty();
    }
};