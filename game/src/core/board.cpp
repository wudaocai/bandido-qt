#include "board.h"
#include <set>
#include <tuple>
#include <QSet>

namespace bandido {
namespace {
const Cell directions[] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
QVector<Exit> ports(const Shape &shape) {
    QVector<Exit> result;
    for (int y = 0; y < shape.height; ++y)
        for (int x = 0; x < shape.width; ++x) {
            if (!shape.path(x, y))
                continue;
            for (const auto direction : directions) {
                const Cell next = Cell{x, y} + direction;
                if (next.x < 0 || next.y < 0 || next.x >= shape.width || next.y >= shape.height)
                    result.append({{x, y}, direction});
            }
        }
    return result;
}
} // namespace

void Board::reset(int exits, bool bandida) {
    difficulty_ = exits;
    bandida_ = bandida;
    placements_.clear();
    cells_.clear();
    insert({-1, {0, 0}, 0});
}

const CardDefinition &Board::definition(const Placement &placement) const {
    if (placement.instanceId == -1)
        return catalog_->definition(catalog_->indexOf(QString(bandida_ ? "bandida_start_" : "start_") +
                                                      QString::number(difficulty_)));
    if (catalog_->card(placement.instanceId).effect == CardEffect::Partner)
        return catalog_->definition(catalog_->indexOf(placement.side == 5 ? "start_5" : "start_6"));
    return catalog_->card(placement.instanceId);
}

Shape Board::shape(const Placement &placement) const {
    return definition(placement).shape.rotated(placement.rotation);
}

const CardDefinition &Board::cardInfo(const Placement &placement) const {
    return placement.instanceId == -1 ? definition(placement) : catalog_->card(placement.instanceId);
}

void Board::insert(const Placement &placement) {
    const auto card = shape(placement);
    for (int y = 0; y < card.height; ++y)
        for (int x = 0; x < card.width; ++x)
            cells_.emplace(placement.origin + Cell{x, y}, card.path(x, y));
    placements_.append(placement);
}

QString Board::validate(const Placement &placement, bool checkRoom) const {
    if (!catalog_ || placement.instanceId < 0 || placement.instanceId >= catalog_->size())
        return QStringLiteral("无效的卡牌。");
    if (bandida_ ? placement.instanceId < 69 : placement.instanceId >= 69)
        return QStringLiteral("这张牌不属于当前模式。");
    if ((placement.side != 5 && placement.side != 6) || placement.rotation < 0 || placement.rotation > 3 ||
        placement.origin.x % 3 || placement.origin.y % 3 || qAbs(placement.origin.x) > 420 ||
        qAbs(placement.origin.y) > 420)
        return QStringLiteral("卡牌需要吸附到网格并按直角旋转。");
    for (const auto &existing : placements_)
        if (existing.instanceId == placement.instanceId)
            return QStringLiteral("这张牌已经在棋盘上。");
    const auto card = shape(placement);
    bool connected = false;
    for (int y = 0; y < card.height; ++y)
        for (int x = 0; x < card.width; ++x) {
            const Cell world = placement.origin + Cell{x, y};
            if (cells_.count(world))
                return QStringLiteral("不能与已有卡牌重叠。");
            for (const auto direction : directions) {
                const auto neighbour = cells_.find(world + direction);
                if (neighbour == cells_.end())
                    continue;
                if (neighbour->second != card.path(x, y))
                    return QStringLiteral("接触边不匹配：隧道不能接到土壤上。");
                connected = connected || card.path(x, y);
            }
        }
    if (!connected)
        return QStringLiteral("至少连接一处已有隧道，不能只碰到角或土壤。");
    if (checkRoom) {
        Board candidate = *this;
        candidate.insert(placement);
        for (const auto &exit : candidate.exits())
            if (!candidate.hasRoom(exit))
                return QStringLiteral("这个摆法会把出口围在无法放入纸牌的空隙中。");
    }
    return {};
}

bool Board::place(const Placement &placement, QString *error) {
    const QString problem = validate(placement);
    if (!problem.isEmpty()) {
        if (error)
            *error = problem;
        return false;
    }
    insert(placement);
    return true;
}

QVector<Exit> Board::exits() const {
    QVector<Exit> result;
    for (const auto &[cell, path] : cells_) {
        if (!path)
            continue;
        for (const auto direction : directions)
            if (!cells_.count(cell + direction))
                result.append({cell, direction});
    }
    return result;
}

bool Board::hasRoom(const Exit &exit) const {
    const auto base = catalog_->definition(catalog_->indexOf("start_6")).shape;
    for (int rotation = 0; rotation < 4; ++rotation) {
        const auto card = base.rotated(rotation);
        for (const auto &port : ports(card)) {
            if (!(port.direction == Cell{-exit.direction.x, -exit.direction.y}))
                continue;
            const Cell origin = exit.cell + exit.direction - port.cell;
            if (origin.x % 3 || origin.y % 3)
                continue;
            bool free = true;
            for (int y = 0; y < card.height && free; ++y)
                for (int x = 0; x < card.width && free; ++x)
                    free = !cells_.count(origin + Cell{x, y});
            if (free)
                return true;
        }
    }
    return false;
}

QVector<Placement> Board::placementsFor(int instanceId, bool firstOnly, int side) const {
    QVector<Placement> result;
    std::set<std::tuple<int, int, int>> seen;
    const auto open = exits();
    for (int rotation = 0; rotation < 4; ++rotation) {
        const auto card = shape({instanceId, {}, rotation, side});
        const auto cardPorts = ports(card);
        for (const auto &exit : open)
            for (const auto &port : cardPorts) {
                if (!(port.direction == Cell{-exit.direction.x, -exit.direction.y}))
                    continue;
                const Cell origin = exit.cell + exit.direction - port.cell;
                if (origin.x % 3 || origin.y % 3 || !seen.emplace(origin.x, origin.y, rotation).second)
                    continue;
                Placement placement{instanceId, origin, rotation, side};
                if (validate(placement).isEmpty()) {
                    result.append(placement);
                    if (firstOnly)
                        return result;
                }
            }
    }
    return result;
}

QVector<Placement> Board::legalPlacements(int instanceId, int side) const {
    return placementsFor(instanceId, false, side);
}
bool Board::canPlace(int instanceId) const {
    return !placementsFor(instanceId, true).isEmpty() ||
           (catalog_->card(instanceId).effect == CardEffect::Partner &&
            !placementsFor(instanceId, true, 5).isEmpty());
}

bool Board::reachable(int fromId, int toId) const {
    std::set<Cell> targets, visited;
    QVector<Cell> queue;
    for (const auto &p : placements_) {
        if (p.instanceId != fromId && p.instanceId != toId)
            continue;
        const auto tile = shape(p);
        for (int y = 0; y < tile.height; ++y)
            for (int x = 0; x < tile.width; ++x)
                if (tile.path(x, y)) {
                    const Cell cell = p.origin + Cell{x, y};
                    if (p.instanceId == toId)
                        targets.insert(cell);
                    if (p.instanceId == fromId && visited.insert(cell).second)
                        queue.append(cell);
                }
    }
    for (int index = 0; index < queue.size(); ++index) {
        const auto cell = queue.at(index);
        if (targets.count(cell))
            return true;
        for (Cell direction : directions) {
            const auto next = cell + direction;
            const auto found = cells_.find(next);
            if (found != cells_.end() && found->second && visited.insert(next).second)
                queue.append(next);
        }
    }
    return false;
}

bool Board::restorePlacements(const QVector<Placement> &placements, QString *error,
                              QVector<int> *disconnected) {
    if (disconnected)
        disconnected->clear();
    auto fail = [&](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    Board candidate(catalog_);
    candidate.reset(difficulty_, bandida_);
    QSet<int> ids;
    for (const auto &p : placements) {
        if (p.instanceId == -1)
            continue;
        if (p.instanceId < 0 || p.instanceId >= catalog_->size() || ids.contains(p.instanceId) ||
            p.rotation < 0 || p.rotation > 3 || (p.side != 5 && p.side != 6) || p.origin.x % 3 ||
            p.origin.y % 3 || qAbs(p.origin.x) > 420 || qAbs(p.origin.y) > 420)
            return fail(QStringLiteral("棋盘卡牌数据无效。"));
        const auto tile = candidate.shape(p);
        for (int y = 0; y < tile.height; ++y)
            for (int x = 0; x < tile.width; ++x)
                if (candidate.cells_.count(p.origin + Cell{x, y}))
                    return fail(QStringLiteral("卡牌重叠。"));
        ids.insert(p.instanceId);
        candidate.insert(p);
    }
    std::map<Cell, int> owners;
    for (const auto &p : candidate.placements_) {
        const auto tile = candidate.shape(p);
        for (int y = 0; y < tile.height; ++y)
            for (int x = 0; x < tile.width; ++x)
                owners[p.origin + Cell{x, y}] = p.instanceId;
    }
    std::map<int, QSet<int>> neighbours;
    for (const auto &[cell, path] : candidate.cells_)
        for (const auto direction : directions) {
            const auto next = candidate.cells_.find(cell + direction);
            if (next == candidate.cells_.end() || owners.at(cell) == owners.at(next->first))
                continue;
            if (path != next->second)
                return fail(QStringLiteral("隧道接触边不匹配。"));
            if (path)
                neighbours[owners.at(cell)].insert(owners.at(next->first));
        }
    QSet<int> reached{-1};
    QVector<int> queue{-1};
    for (int index = 0; index < queue.size(); ++index)
        for (int id : neighbours[queue.at(index)])
            if (!reached.contains(id)) {
                reached.insert(id);
                queue.append(id);
            }
    if (reached.size() != candidate.placements_.size()) {
        if (disconnected)
            for (const auto &p : candidate.placements_)
                if (!reached.contains(p.instanceId))
                    disconnected->append(p.instanceId);
        return fail(QStringLiteral("有 %1 张牌的隧道无法连回起始囚室。")
                        .arg(candidate.placements_.size() - reached.size()));
    }
    for (const auto &exit : candidate.exits())
        if (!candidate.hasRoom(exit))
            return fail(QStringLiteral("出口被困在无法放牌的空隙中。"));
    *this = std::move(candidate);
    return true;
}

bool Board::remove(const QVector<int> &ids, QString *error, QVector<int> *disconnected) {
    if (disconnected)
        disconnected->clear();
    QSet<int> unique;
    QVector<Placement> remaining;
    for (int id : ids) {
        if (id < 0 || unique.contains(id)) {
            if (error)
                *error = QStringLiteral("不能移除起始牌或重复选择。");
            return false;
        }
        unique.insert(id);
    }
    for (const auto &p : placements_) {
        if (!unique.contains(p.instanceId))
            remaining.append(p);
        else
            unique.remove(p.instanceId);
    }
    if (!unique.isEmpty()) {
        if (error)
            *error = QStringLiteral("选择的卡牌不在桌面上。");
        return false;
    }
    return restorePlacements(remaining, error, disconnected);
}

} // namespace bandido
