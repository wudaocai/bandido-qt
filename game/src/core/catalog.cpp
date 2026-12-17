#include "catalog.h"
#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <stdexcept>

static void initializeCatalogResource() {
    Q_INIT_RESOURCE(bandido_catalog);
}

namespace bandido {

Shape Shape::rotated(int quarterTurns) const {
    Shape result = *this;
    for (int turn = 0; turn < ((quarterTurns % 4) + 4) % 4; ++turn) {
        Shape next;
        next.width = result.height;
        next.height = result.width;
        next.paths.resize(next.width * next.height);
        for (int y = 0; y < result.height; ++y)
            for (int x = 0; x < result.width; ++x)
                next.paths[x * next.width + result.height - 1 - y] = result.path(x, y);
        result = std::move(next);
    }
    return result;
}

Catalog Catalog::loadDefault() {
    initializeCatalogResource();
    QFile file(":/bandido/cards/catalog.json");
    if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error("Cannot read card catalog");
    auto catalog = fromJson(file.readAll());
    QFile bandida(":/bandido/cards/bandida.json");
    if (!bandida.open(QIODevice::ReadOnly))
        throw std::runtime_error("Cannot read Bandida catalog");
    catalog.appendBandida(bandida.readAll());
    return catalog;
}

Catalog Catalog::fromJson(const QByteArray &bytes) {
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        throw std::runtime_error("Invalid card catalog JSON");
    Catalog result;
    result.hash_ = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
    result.version_ = document.object().value("version").toString();
    QSet<QString> ids;
    for (const auto &value : document.object().value("cards").toArray()) {
        const auto object = value.toObject();
        CardDefinition card;
        card.id = object.value("id").toString();
        card.name = object.value("name").toString();
        card.count = object.value("count").toInt(-1);
        card.endTile = object.value("endTile").toBool();
        const auto rows = object.value("rows").toArray();
        if (card.id.isEmpty() || ids.contains(card.id) || rows.size() != 3 || card.count < 0 ||
            card.count > 3)
            throw std::runtime_error("Invalid card definition");
        ids.insert(card.id);
        for (const auto &row : rows) {
            const QString line = row.toString();
            if (line.size() != 6)
                throw std::runtime_error("Invalid card dimensions");
            for (const auto character : line) {
                if (character != '0' && character != '1')
                    throw std::runtime_error("Invalid path data");
                card.shape.paths.append(character == '1');
            }
        }
        const int index = result.definitions_.size();
        result.definitions_.append(card);
        for (int repeat = 0; repeat < card.count; ++repeat)
            result.instanceDefinitions_.append(index);
    }
    if (result.instanceDefinitions_.size() != 69 || result.indexOf("start_5") < 0 ||
        result.indexOf("start_6") < 0 || result.version_.isEmpty())
        throw std::runtime_error("Catalog is incomplete");
    return result;
}

const CardDefinition &Catalog::definition(int index) const {
    if (index < 0 || index >= definitions_.size())
        throw std::out_of_range("Unknown card definition");
    return definitions_.at(index);
}

int Catalog::indexOf(const QString &id) const {
    for (int index = 0; index < definitions_.size(); ++index)
        if (definitions_.at(index).id == id)
            return index;
    return -1;
}

const CardDefinition &Catalog::card(int instanceId) const {
    if (instanceId < 0 || instanceId >= instanceDefinitions_.size())
        throw std::out_of_range("Unknown card instance");
    return definition(instanceDefinitions_.at(instanceId));
}

QVector<int> Catalog::cardIds() const {
    QVector<int> result;
    for (int id = 0; id < 69; ++id)
        result.append(id);
    return result;
}

QVector<int> Catalog::bandidaCardIds() const {
    QVector<int> result;
    for (int id = 69; id < instanceDefinitions_.size(); ++id)
        result.append(id);
    return result;
}

void Catalog::appendBandida(const QByteArray &bytes) {
    // shortcut: use the compatible deck until physical card shapes are audited.
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        throw std::runtime_error("Invalid Bandida catalog");
    bandidaHash_ = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
    for (const auto &value : document.object().value("cards").toArray()) {
        const auto object = value.toObject();
        const int base = indexOf(object.value("base").toString());
        const int effect = object.value("effect").toInt(-1);
        const int count = object.value("count").toInt(-1);
        const QString id = object.value("id").toString();
        if (base < 0 || effect < 0 || effect > 9 || count < 0 || count > 3 || id.isEmpty() ||
            indexOf(id) >= 0)
            throw std::runtime_error("Invalid Bandida definition");
        auto card = definition(base);
        card.id = id;
        card.name = object.value("name").toString();
        card.count = count;
        card.effect = static_cast<CardEffect>(effect);
        const int index = definitions_.size();
        definitions_.append(card);
        for (int n = 0; n < count; ++n)
            instanceDefinitions_.append(index);
    }
    if (size() != 140 || indexOf("bandida_start_5") < 0 || indexOf("bandida_start_6") < 0)
        throw std::runtime_error("Bandida catalog is incomplete");
}

} // namespace bandido
