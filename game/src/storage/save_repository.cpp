#include "save_repository.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

namespace bandido {
QString SaveRepository::defaultPath() {
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/bandido-autosave.json";
}

bool SaveRepository::save(const QString &path, const Session &session, QString *error) {
    if (!session.started()) { if (error) *error = QStringLiteral("没有可以保存的对局。"); return false; }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) { if (error) *error = file.errorString(); return false; }
    const auto bytes = QJsonDocument(session.toJson()).toJson(QJsonDocument::Compact);
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        if (error) *error = file.errorString();
        return false;
    }
    return true;
}

bool SaveRepository::load(const QString &path, Session *session, QString *error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { if (error) *error = file.errorString(); return false; }
    if (file.size() > 16 * 1024 * 1024) {
        if (error) *error = QStringLiteral("存档超过 16 MB，无法作为正常对局载入。");
        return false;
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) *error = QStringLiteral("存档不是有效的 JSON 对局。");
        return false;
    }
    return session->restore(document.object(), error);
}
}
