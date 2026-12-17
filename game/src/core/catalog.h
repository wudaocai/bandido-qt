#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>
#include <map>

namespace bandido {

enum class CardEffect {
    None,
    Backpack,
    Dynamite,
    BrokenTool,
    Map,
    Bottle,
    AlarmHand,
    AlarmDeck,
    Ladder,
    Partner
};

struct Cell {
    int x = 0;
    int y = 0;
    bool operator==(const Cell &other) const { return x == other.x && y == other.y; }
    bool operator<(const Cell &other) const { return y < other.y || (y == other.y && x < other.x); }
    Cell operator+(Cell other) const { return {x + other.x, y + other.y}; }
    Cell operator-(Cell other) const { return {x - other.x, y - other.y}; }
};

struct Shape {
    int width = 6;
    int height = 3;
    QVector<bool> paths;
    bool path(int x, int y) const { return paths.at(y * width + x); }
    Shape rotated(int quarterTurns) const;
};

struct CardDefinition {
    QString id;
    QString name;
    int count = 0;
    bool endTile = false;
    Shape shape;
    CardEffect effect = CardEffect::None;
};

class Catalog {
  public:
    static Catalog loadDefault();
    static Catalog fromJson(const QByteArray &bytes);
    const CardDefinition &definition(int index) const;
    int indexOf(const QString &id) const;
    const CardDefinition &card(int instanceId) const;
    const QVector<CardDefinition> &definitions() const { return definitions_; }
    QVector<int> cardIds() const;
    QVector<int> bandidaCardIds() const;
    int size() const { return instanceDefinitions_.size(); }
    const QString &bandidaHash() const { return bandidaHash_; }
    const QString &hash() const { return hash_; }
    const QString &version() const { return version_; }

  private:
    void appendBandida(const QByteArray &bytes);
    QVector<CardDefinition> definitions_;
    QVector<int> instanceDefinitions_;
    QString hash_;
    QString version_;
    QString bandidaHash_;
};

} // namespace bandido
