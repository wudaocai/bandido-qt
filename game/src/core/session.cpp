#include "session.h"
#include <QSet>
#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>

namespace bandido {
namespace {
constexpr auto RulesVersion = "bandido-local-handout-1";
QJsonArray integerArray(const QVector<int> &values) {
    QJsonArray result;
    for (int value : values)
        result.append(value);
    return result;
}
bool integer(const QJsonValue &value, int minimum, int maximum, int *result) {
    if (!value.isDouble())
        return false;
    const double number = value.toDouble();
    if (!std::isfinite(number) || number != std::floor(number) || number < minimum || number > maximum)
        return false;
    *result = static_cast<int>(number);
    return true;
}
} // namespace

Session::Session(const Catalog &catalog) : catalog_(&catalog), board_(&catalog) {
}

void Session::start(const QStringList &names, int difficulty, quint32 seed, GameMode mode) {
    if (names.size() < 1 || names.size() > 4 || (difficulty != 5 && difficulty != 6))
        throw std::invalid_argument("Invalid game setup");
    if (static_cast<int>(mode) < 0 || static_cast<int>(mode) > 3)
        throw std::invalid_argument("Invalid mode");
    mode_ = mode;
    phase_ = TurnPhase::Ready;
    discarded_.clear();
    turnOwner_ = pendingRefill_ = drawRemaining_ = extraPlays_ = mapCount_ = discardCursor_ =
        exchangePasses_ = 0;
    forcedCard_ = silentOwner_ = -1;
    exchangeDraw_ = false;
    for (const auto &name : names)
        if (name.trimmed().isEmpty() || name.trimmed().size() > 24)
            throw std::invalid_argument("Player names must contain 1 to 24 characters");
    players_.clear();
    for (const auto &name : names)
        players_.append({name.trimmed().left(24), {}});
    deck_ = modeCards();
    std::mt19937 random(seed);
    for (int index = deck_.size() - 1; index > 0; --index) {
        std::uniform_int_distribution<int> distribution(0, index);
        const int other = distribution(random);
        qSwap(deck_[index], deck_[other]);
    }
    board_.reset(difficulty, mode_ != GameMode::Bandido);
    currentPlayer_ = 0;
    turn_ = 1;
    seed_ = seed;
    outcome_ = Outcome::Playing;
    outcomeReason_.clear();
    elapsedSeconds_ = 0;
    history_ = {};
    for (auto &player : players_)
        draw(player, 3);
    record(QStringLiteral("游戏开始"));
}

void Session::draw(Player &player, int count) {
    std::mt19937 random(seed_ + count + player.hand.size());
    while (count > 0 && !deck_.isEmpty()) {
        const int id = deck_.takeFirst();
        const auto effect = catalog_->card(id).effect;
        if (mode_ != GameMode::Bandido &&
            (effect == CardEffect::AlarmHand || effect == CardEffect::AlarmDeck)) {
            deck_.append(id);
            std::shuffle(deck_.begin(), deck_.end(), random);
            continue;
        }
        player.hand.append(id);
        --count;
    }
}

bool Session::handHasMove() const {
    if (!started() || outcome_ != Outcome::Playing)
        return false;
    if (phase_ == TurnPhase::MapRemoval || phase_ == TurnPhase::AlarmDiscard)
        return true;
    if (phase_ == TurnPhase::AlarmPlacement)
        return board_.canPlace(forcedCard_);
    for (const int id : currentPlayer().hand)
        if (board_.canPlace(id))
            return true;
    return false;
}

void Session::assess() {
    if (mode_ != GameMode::Bandido) {
        assessBandida();
        return;
    }
    if (board_.exits().isEmpty()) {
        outcome_ = Outcome::Won;
        outcomeReason_ = QStringLiteral("所有隧道出口都已封闭，班迪多无路可逃！");
        return;
    }
    QSet<QString> checked;
    auto canUse = [&](int id) {
        const auto &definition = catalog_->card(id);
        if (checked.contains(definition.id))
            return false;
        checked.insert(definition.id);
        return board_.canPlace(id);
    };
    // Only search the unseen deck if the entire visible hand pool is blocked.
    for (const auto &player : players_)
        for (int id : player.hand)
            if (canUse(id))
                return;
    for (int id : deck_)
        if (canUse(id))
            return;
    outcome_ = Outcome::Lost;
    outcomeReason_ = deck_.isEmpty()
                         ? QStringLiteral("剩余手牌也无法封住出口，班迪多逃脱了。")
                         : QStringLiteral("所有剩余卡牌都无法再接入棋盘，本局无法继续。班迪多逃脱了。");
}

void Session::nextPlayer() {
    if (outcome_ != Outcome::Playing)
        return;
    for (int step = 0; step < players_.size(); ++step) {
        currentPlayer_ = (currentPlayer_ + 1) % players_.size();
        if (!players_.at(currentPlayer_).hand.isEmpty())
            break;
    }
    ++turn_;
}

bool Session::play(int handIndex, Cell origin, int rotation, QString *error, int side) {
    if (mode_ != GameMode::Bandido)
        return playBandida(handIndex, origin, rotation, side, error);
    if (!started() || outcome_ != Outcome::Playing || handIndex < 0 ||
        handIndex >= currentPlayer().hand.size()) {
        if (error)
            *error = QStringLiteral("当前不能打出这张牌。");
        return false;
    }
    auto &player = players_[currentPlayer_];
    const int cardId = player.hand.at(handIndex);
    if (!board_.place({cardId, origin, rotation}, error))
        return false;
    const QString label = QStringLiteral("%1 摆放 %2").arg(player.name, catalog_->card(cardId).name);
    player.hand.removeAt(handIndex);
    if (!board_.exits().isEmpty())
        draw(player, 1);
    assess();
    nextPlayer();
    record(label);
    return true;
}

bool Session::exchange(QString *error) {
    if (!started() || outcome_ != Outcome::Playing || handHasMove()) {
        if (error)
            *error = QStringLiteral("只有全部手牌都无法摆放时，才可以换牌。");
        return false;
    }
    auto &player = players_[currentPlayer_];
    if (mode_ != GameMode::Bandido) {
        if (phase_ != TurnPhase::Ready || player.hand.isEmpty())
            return false;
        const int count = player.hand.size();
        deck_ += player.hand;
        player.hand.clear();
        drawRemaining_ = count;
        exchangeDraw_ = true;
        turnOwner_ = currentPlayer_;
        resumeDraw();
        record(QStringLiteral("%1 换牌").arg(player.name));
        return true;
    }
    const QString label = QStringLiteral("%1 无合法摆法，换牌并结束回合").arg(player.name);
    deck_ += player.hand;
    player.hand.clear();
    draw(player, 3);
    assess();
    nextPlayer();
    record(label);
    return true;
}

void Session::record(const QString &label) {
    history_.append(QJsonObject{{"label", label}, {"state", toJson(false)}});
}

QJsonObject Session::toJson(bool includeHistory) const {
    QJsonArray players;
    for (const auto &player : players_)
        players.append(QJsonObject{{"name", player.name}, {"hand", integerArray(player.hand)}});
    QJsonArray board;
    for (const auto &placement : board_.placements()) {
        if (placement.instanceId < 0)
            continue;
        board.append(QJsonObject{{"card", placement.instanceId},
                                 {"x", placement.origin.x},
                                 {"y", placement.origin.y},
                                 {"rotation", placement.rotation}});
    }
    QJsonObject result{{"format", 1},
                       {"rules", RulesVersion},
                       {"catalogHash", catalog_->hash()},
                       {"difficulty", board_.difficulty()},
                       {"players", players},
                       {"deck", integerArray(deck_)},
                       {"board", board},
                       {"currentPlayer", currentPlayer_},
                       {"turn", turn_},
                       {"seed", static_cast<double>(seed_)},
                       {"outcome", static_cast<int>(outcome_)},
                       {"reason", outcomeReason_},
                       {"elapsedSeconds", elapsedSeconds_}};
    if (mode_ != GameMode::Bandido) {
        result["format"] = 2;
        result["rules"] = "bandida-compatible-1";
        result["catalogHash"] = catalog_->bandidaHash();
        result["mode"] = static_cast<int>(mode_);
        QJsonArray broken;
        for (const auto &player : players_)
            broken.append(player.brokenTool);
        result["brokenTools"] = broken;
        result["discarded"] = integerArray(discarded_);
        result["phase"] = static_cast<int>(phase_);
        result["turnOwner"] = turnOwner_;
        result["pendingRefill"] = pendingRefill_;
        result["drawRemaining"] = drawRemaining_;
        result["extraPlays"] = extraPlays_;
        result["forcedCard"] = forcedCard_;
        result["mapCount"] = mapCount_;
        result["silentOwner"] = silentOwner_;
        result["discardCursor"] = discardCursor_;
        result["exchangePasses"] = exchangePasses_;
        result["exchangeDraw"] = exchangeDraw_;
        for (int i = 0; i < board.size(); ++i) {
            auto entry = board[i].toObject();
            entry["side"] = board_.placements().at(i + 1).side;
            board[i] = entry;
        }
        result["board"] = board;
    }
    if (includeHistory)
        result.insert("history", history_);
    return result;
}

bool Session::readState(const QJsonObject &json, QString *error) {
    if (json.value("format") == 2)
        return readBandidaState(json, error);
    auto fail = [&](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    if (json.value("format") != 1 || json.value("rules").toString() != RulesVersion ||
        json.value("catalogHash").toString() != catalog_->hash())
        return fail(QStringLiteral("存档格式、规则版本或牌库与当前程序不一致。"));
    int difficulty;
    if (!integer(json.value("difficulty"), 5, 6, &difficulty))
        return fail(QStringLiteral("存档难度无效。"));
    board_.reset(difficulty);
    players_.clear();
    deck_.clear();
    QSet<int> seen;
    auto readIds = [&](const QJsonValue &value, QVector<int> *destination) {
        if (!value.isArray())
            return false;
        for (const auto &entry : value.toArray()) {
            int id;
            if (!integer(entry, 0, 68, &id) || seen.contains(id))
                return false;
            seen.insert(id);
            destination->append(id);
        }
        return true;
    };
    const auto playersValue = json.value("players");
    if (!playersValue.isArray() || playersValue.toArray().size() < 1 || playersValue.toArray().size() > 4)
        return fail(QStringLiteral("存档玩家信息无效。"));
    for (const auto &entry : playersValue.toArray()) {
        const auto object = entry.toObject();
        Player player{object.value("name").toString(), {}};
        if (player.name.isEmpty() || player.name.size() > 24 ||
            !readIds(object.value("hand"), &player.hand) || player.hand.size() > 3)
            return fail(QStringLiteral("存档手牌无效或重复。"));
        players_.append(player);
    }
    if (!readIds(json.value("deck"), &deck_) || !json.value("board").isArray())
        return fail(QStringLiteral("存档牌堆无效。"));
    for (const auto &entry : json.value("board").toArray()) {
        const auto object = entry.toObject();
        Placement placement;
        if (!integer(object.value("card"), 0, 68, &placement.instanceId) ||
            !integer(object.value("x"), -420, 420, &placement.origin.x) ||
            !integer(object.value("y"), -420, 420, &placement.origin.y) ||
            !integer(object.value("rotation"), 0, 3, &placement.rotation) ||
            seen.contains(placement.instanceId) || !board_.place(placement))
            return fail(QStringLiteral("棋盘包含非法或重复卡牌。"));
        seen.insert(placement.instanceId);
    }
    if (seen.size() != 69 || !integer(json.value("currentPlayer"), 0, players_.size() - 1, &currentPlayer_) ||
        !integer(json.value("turn"), 1, 1000000, &turn_) ||
        !integer(json.value("elapsedSeconds"), 0, 31536000, &elapsedSeconds_))
        return fail(QStringLiteral("存档未保存全部 69 张牌或回合数据无效。"));
    const double seed = json.value("seed").toDouble(-1);
    if (!std::isfinite(seed) || seed != std::floor(seed) || seed < 0 || seed > 4294967295.0)
        return fail(QStringLiteral("随机种子无效。"));
    seed_ = static_cast<quint32>(seed);
    int outcome;
    if (!integer(json.value("outcome"), 0, 2, &outcome))
        return fail(QStringLiteral("存档结果无效。"));
    outcome_ = Outcome::Playing;
    outcomeReason_.clear();
    assess();
    if (static_cast<int>(outcome_) != outcome)
        return fail(QStringLiteral("存档结果与棋盘不一致。"));
    if (outcome_ == Outcome::Playing && currentPlayer().hand.isEmpty())
        return fail(QStringLiteral("当前玩家没有可操作手牌。"));
    return true;
}

bool Session::restore(const QJsonObject &json, QString *error, bool withHistory) {
    Session candidate(*catalog_);
    if (!candidate.readState(json, error))
        return false;
    if (withHistory) {
        if (!json.value("history").isArray()) {
            if (error)
                *error = QStringLiteral("存档缺少行动记录。");
            return false;
        }
        candidate.history_ = json.value("history").toArray();
        if (candidate.history_.isEmpty() || candidate.history_.size() > 10000) {
            if (error)
                *error = QStringLiteral("行动记录数量无效。");
            return false;
        }
        for (const auto &entry : candidate.history_) {
            Session checkpoint(*catalog_);
            if (!entry.isObject() ||
                !checkpoint.restore(entry.toObject().value("state").toObject(), error, false))
                return false;
        }
        const auto last = candidate.history_.last().toObject().value("state").toObject();
        auto expected = candidate.toJson(false);
        auto compared = last;
        expected.remove("elapsedSeconds");
        compared.remove("elapsedSeconds");
        if (expected != compared) {
            if (error)
                *error = QStringLiteral("当前局面与最后一条行动记录不一致。");
            return false;
        }
    }
    *this = std::move(candidate);
    return true;
}

bool Session::readBandidaState(const QJsonObject &json, QString *error) {
    auto fail = [&](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    int mode, phase, difficulty, outcome;
    if (json.value("rules") != "bandida-compatible-1" ||
        json.value("catalogHash") != catalog_->bandidaHash() || !integer(json.value("mode"), 1, 3, &mode) ||
        !integer(json.value("phase"), 0, 3, &phase) ||
        !integer(json.value("difficulty"), 5, 6, &difficulty) ||
        !integer(json.value("outcome"), 0, 2, &outcome))
        return fail(QStringLiteral("班迪妲存档版本或模式无效。"));
    mode_ = static_cast<GameMode>(mode);
    phase_ = static_cast<TurnPhase>(phase);
    board_.reset(difficulty, true);
    QSet<int> expected, seen;
    for (int id : modeCards())
        expected.insert(id);
    auto readIds = [&](const QJsonValue &value, QVector<int> *destination) {
        if (!value.isArray())
            return false;
        for (const auto &entry : value.toArray()) {
            int id;
            if (!integer(entry, 69, catalog_->size() - 1, &id) || !expected.contains(id) || seen.contains(id))
                return false;
            destination->append(id);
            seen.insert(id);
        }
        return true;
    };
    if (!json.value("players").isArray() || !json.value("brokenTools").isArray())
        return fail(QStringLiteral("玩家数据无效。"));
    const auto players = json.value("players").toArray();
    const auto broken = json.value("brokenTools").toArray();
    if (players.isEmpty() || players.size() > 4 || players.size() != broken.size())
        return fail(QStringLiteral("玩家数量无效。"));
    players_.clear();
    for (int i = 0; i < players.size(); ++i) {
        const auto object = players.at(i).toObject();
        Player player{object.value("name").toString(), {}};
        if (player.name.trimmed().isEmpty() || player.name.size() > 24 || !broken.at(i).isBool() ||
            !readIds(object.value("hand"), &player.hand) || player.hand.size() > 16)
            return fail(QStringLiteral("手牌无效。"));
        player.brokenTool = broken.at(i).toBool();
        players_.append(player);
    }
    deck_.clear();
    discarded_.clear();
    if (!readIds(json.value("deck"), &deck_) || !readIds(json.value("discarded"), &discarded_) ||
        !json.value("board").isArray())
        return fail(QStringLiteral("牌堆或弃牌无效。"));
    QVector<Placement> placements;
    for (const auto &entry : json.value("board").toArray()) {
        const auto object = entry.toObject();
        Placement p;
        if (!integer(object.value("card"), 69, catalog_->size() - 1, &p.instanceId) ||
            !expected.contains(p.instanceId) || seen.contains(p.instanceId) ||
            !integer(object.value("x"), -420, 420, &p.origin.x) ||
            !integer(object.value("y"), -420, 420, &p.origin.y) ||
            !integer(object.value("rotation"), 0, 3, &p.rotation) ||
            !integer(object.value("side"), 5, 6, &p.side))
            return fail(QStringLiteral("棋盘数据无效。"));
        placements.append(p);
        seen.insert(p.instanceId);
    }
    if (seen != expected || !board_.restorePlacements(placements, error))
        return fail(QStringLiteral("牌张不完整或地道无效。"));
    if (!integer(json.value("currentPlayer"), 0, players_.size() - 1, &currentPlayer_) ||
        !integer(json.value("turnOwner"), 0, players_.size() - 1, &turnOwner_) ||
        !integer(json.value("turn"), 1, 1000000, &turn_) ||
        !integer(json.value("elapsedSeconds"), 0, 31536000, &elapsedSeconds_) ||
        !integer(json.value("pendingRefill"), 0, 16, &pendingRefill_) ||
        !integer(json.value("drawRemaining"), 0, 16, &drawRemaining_) ||
        !integer(json.value("extraPlays"), 0, 1, &extraPlays_) ||
        !integer(json.value("forcedCard"), -1, catalog_->size() - 1, &forcedCard_) ||
        !integer(json.value("mapCount"), 0, 3, &mapCount_) ||
        !integer(json.value("silentOwner"), -1, players_.size() - 1, &silentOwner_) ||
        !integer(json.value("discardCursor"), 0, players_.size(), &discardCursor_) ||
        !integer(json.value("exchangePasses"), 0, 1000000, &exchangePasses_) ||
        !json.value("exchangeDraw").isBool())
        return fail(QStringLiteral("道具行动状态无效。"));
    exchangeDraw_ = json.value("exchangeDraw").toBool();
    const double seed = json.value("seed").toDouble(-1);
    if (!std::isfinite(seed) || seed != std::floor(seed) || seed < 0 || seed > 4294967295.0)
        return fail(QStringLiteral("种子无效。"));
    seed_ = static_cast<quint32>(seed);
    if (phase_ == TurnPhase::AlarmPlacement) {
        if (!currentPlayer().hand.contains(forcedCard_) || currentPlayer_ != turnOwner_ ||
            drawRemaining_ == 0)
            return fail(QStringLiteral("警报等待状态无效。"));
        const auto effect = catalog_->card(forcedCard_).effect;
        if (effect != CardEffect::AlarmHand && effect != CardEffect::AlarmDeck)
            return fail(QStringLiteral("警报卡牌无效。"));
    } else if (forcedCard_ != -1)
        return fail(QStringLiteral("非警报阶段持有强制卡牌。"));
    if ((phase_ == TurnPhase::MapRemoval) != (mapCount_ > 0) ||
        (phase_ == TurnPhase::MapRemoval &&
         (!pendingRefill_ || currentPlayer_ != turnOwner_ || !mapRemovalPossible(mapCount_))) ||
        (phase_ == TurnPhase::Ready && (drawRemaining_ || (extraPlays_ == 0 && pendingRefill_))) ||
        (phase_ == TurnPhase::Ready && (currentPlayer_ != turnOwner_ || (extraPlays_ && !handHasMove()))) ||
        (phase_ == TurnPhase::AlarmDiscard &&
         (currentPlayer_ != discardCursor_ || currentPlayer().hand.isEmpty() || !drawRemaining_)))
        return fail(QStringLiteral("行动阶段与数据不一致。"));
    outcome_ = Outcome::Playing;
    outcomeReason_.clear();
    if (phase_ == TurnPhase::AlarmPlacement && !board_.canPlace(forcedCard_)) {
        outcome_ = Outcome::Lost;
        outcomeReason_ = QStringLiteral("警报牌无法接入地道。");
    } else
        assessBandida();
    if (phase_ == TurnPhase::Ready && outcome_ == Outcome::Playing) {
        bool empty = true;
        for (const auto &player : players_)
            empty = empty && player.hand.isEmpty();
        if (empty) {
            outcome_ = Outcome::Lost;
            outcomeReason_ = QStringLiteral("所有玩家都没有手牌，无法继续。");
        }
    }
    if (static_cast<int>(outcome_) != outcome)
        return fail(QStringLiteral("结果与棋盘不一致。"));
    return true;
}

} // namespace bandido
