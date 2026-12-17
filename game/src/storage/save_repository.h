#pragma once
#include "core/session.h"

namespace bandido {
class SaveRepository {
public:
    static bool save(const QString &path, const Session &session, QString *error = nullptr);
    static bool load(const QString &path, Session *session, QString *error = nullptr);
    static QString defaultPath();
};
}
