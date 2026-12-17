#pragma once
#include "catalog.h"

namespace bandido {

struct Placement {
    int instanceId = -1;
    Cell origin;
    int rotation = 0;
    int side = 6;
};

struct Exit {
    Cell cell;
    Cell direction;
};

class Board {
  public:
    explicit Board(const Catalog *catalog = nullptr) : catalog_(catalog) {}
    void reset(int exits, bool bandida = false);
    const CardDefinition &definition(const Placement &placement) const;
    const CardDefinition &cardInfo(const Placement &placement) const;
    bool remove(const QVector<int> &ids, QString *error = nullptr, QVector<int> *disconnected = nullptr);
    bool restorePlacements(const QVector<Placement> &placements, QString *error = nullptr,
                           QVector<int> *disconnected = nullptr);
    bool reachable(int fromId, int toId) const;
    bool bandida() const { return bandida_; }
    QString validate(const Placement &placement, bool checkRoom = true) const;
    bool place(const Placement &placement, QString *error = nullptr);
    QVector<Placement> legalPlacements(int instanceId, int side = 6) const;
    bool canPlace(int instanceId) const;
    QVector<Exit> exits() const;
    const QVector<Placement> &placements() const { return placements_; }
    Shape shape(const Placement &placement) const;
    int difficulty() const { return difficulty_; }

  private:
    QVector<Placement> placementsFor(int instanceId, bool firstOnly, int side = 6) const;
    void insert(const Placement &placement);
    bool hasRoom(const Exit &exit) const;
    const Catalog *catalog_ = nullptr;
    int difficulty_ = 5;
    bool bandida_ = false;
    QVector<Placement> placements_;
    std::map<Cell, bool> cells_;
};

} // namespace bandido
