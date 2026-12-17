#include "session.h"
#include <QSet>
#include <algorithm>
#include <random>

namespace bandido {
QVector<int> Session::modeCards() const {
    if (mode_ == GameMode::Bandido)
        return catalog_->cardIds();
    auto ids = catalog_->bandidaCardIds();
    ids.erase(std::remove_if(ids.begin(), ids.end(),
                             [this](int id) {
                                 const auto effect = catalog_->card(id).effect;
                                 return (effect == CardEffect::Ladder && mode_ == GameMode::Capture) ||
                                        (effect == CardEffect::Partner && mode_ != GameMode::Lovers);
                             }),
              ids.end());
    return ids;
}

QString Session::actionPrompt() const {
    switch (phase_) {
    case TurnPhase::MapRemoval:
        return QStringLiteral("地图 · 选择 %1 张可移除的牌").arg(mapCount_);
    case TurnPhase::AlarmPlacement:
        return QStringLiteral("警报 · 先放置铃铛牌");
    case TurnPhase::AlarmDiscard:
        return QStringLiteral("警报 · %1 选择一张手牌弃掉").arg(currentPlayer().name);
    case TurnPhase::Ready:
        break;
    }
    if (extraPlays_ > 0)
        return QStringLiteral("炸药 · 再出一张");
    if (currentPlayer().brokenTool)
        return QStringLiteral("工具损坏 · 手牌用完后补三张");
    if (silentRound())
        return QStringLiteral("水瓶 · 暂停交流");
    return {};
}

void Session::assessBandida() {
    if (phase_ != TurnPhase::Ready || extraPlays_ > 0 || drawRemaining_ > 0 || pendingRefill_ > 0)
        return;
    BandidaGoal goal;
    goal.ordinaryExits = board_.exits().size();
    for (const auto &p : board_.placements()) {
        if (p.instanceId < 0)
            continue;
        const auto effect = catalog_->card(p.instanceId).effect;
        if (effect == CardEffect::Ladder) {
            goal.ladderPlaced = true;
            goal.ladderReachable = board_.reachable(-1, p.instanceId);
        }
        if (effect == CardEffect::Partner) {
            goal.bandidoPlaced = true;
            goal.prisonersConnected = board_.reachable(-1, p.instanceId);
        }
    }
    goal.drawPileEmpty = deck_.isEmpty();
    const auto result = evaluateBandidaGoal(static_cast<BandidaMode>(static_cast<int>(mode_) - 1), goal);
    if (result == GoalResult::Won) {
        outcome_ = Outcome::Won;
        outcomeReason_ = mode_ == GameMode::Capture ? QStringLiteral("所有出口都封住了！")
                                                    : QStringLiteral("通向梯子的逃脱路线完成了！");
    } else if (result == GoalResult::Lost) {
        outcome_ = Outcome::Lost;
        outcomeReason_ = goal.ordinaryExits == 0 ? QStringLiteral("地道过早封闭，逃脱目标尚未完成。")
                                                 : QStringLiteral("牌堆耗尽，目标尚未完成。");
    } else if (exchangePasses_ >= modeCards().size() * players_.size()) {
        outcome_ = Outcome::Lost;
        outcomeReason_ = QStringLiteral("所有剩余牌都无法接入，地道已无法继续。");
    }
}

QVector<int> Session::removableCards() const {
    QVector<int> ids;
    for (const auto &p : board_.placements()) {
        if (p.instanceId < 0)
            continue;
        const auto effect = catalog_->card(p.instanceId).effect;
        if (effect != CardEffect::Ladder && effect != CardEffect::Partner)
            ids.append(p.instanceId);
    }
    return ids;
}

bool Session::mapRemovalPossible(int count) const {
    const auto ids = removableCards();
    for (int a = 0; a < ids.size(); ++a)
        for (int b = (count > 1 ? a + 1 : a); b < ids.size(); ++b)
            for (int c = (count > 2 ? b + 1 : b); c < ids.size(); ++c) {
                QVector<int> group{ids.at(a)};
                if (count > 1)
                    group.append(ids.at(b));
                if (count > 2)
                    group.append(ids.at(c));
                Board candidate = board_;
                if (candidate.remove(group))
                    return true;
                if (count < 3)
                    break;
            }
    return false;
}

bool Session::playBandida(int handIndex, Cell origin, int rotation, int side, QString *error) {
    auto fail = [&](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    if (!started() || outcome_ != Outcome::Playing ||
        (phase_ != TurnPhase::Ready && phase_ != TurnPhase::AlarmPlacement) || handIndex < 0 ||
        handIndex >= currentPlayer().hand.size())
        return fail(QStringLiteral("先完成当前道具行动。"));
    auto &player = players_[currentPlayer_];
    const int id = player.hand.at(handIndex);
    if (phase_ == TurnPhase::AlarmPlacement && id != forcedCard_)
        return fail(QStringLiteral("必须先放置警报牌。"));
    if (!board_.place({id, origin, rotation, side}, error))
        return false;
    player.hand.removeAt(handIndex);
    const auto effect = catalog_->card(id).effect;
    const QString label = QStringLiteral("%1 摆放 %2").arg(player.name, catalog_->card(id).name);
    exchangePasses_ = 0;
    if (phase_ == TurnPhase::AlarmPlacement) {
        forcedCard_ = -1;
        if (effect == CardEffect::AlarmHand) {
            phase_ = TurnPhase::AlarmDiscard;
            discardCursor_ = 0;
            advanceDiscard();
        } else {
            phase_ = TurnPhase::Ready;
            discardDeckAlarm();
            resumeDraw();
        }
        record(label);
        return true;
    }
    if (silentOwner_ == currentPlayer_)
        silentOwner_ = -1;
    if (extraPlays_ > 0)
        --extraPlays_;
    ++pendingRefill_;
    if (effect == CardEffect::Backpack)
        ++pendingRefill_;
    if (effect == CardEffect::Dynamite)
        ++extraPlays_;
    if (effect == CardEffect::BrokenTool)
        player.brokenTool = true;
    if (effect == CardEffect::Bottle)
        silentOwner_ = currentPlayer_;
    turnOwner_ = currentPlayer_;
    if (effect == CardEffect::Map) {
        phase_ = TurnPhase::MapRemoval;
        mapCount_ = 0;
        // shortcut: allow fewer removals when three are impossible; audit against physical rules.
        for (int count = 3; count > 0 && !mapCount_; --count)
            if (mapRemovalPossible(count))
                mapCount_ = count;
        if (!mapCount_)
            finishBandidaAction();
    } else
        finishBandidaAction();
    record(label);
    return true;
}

void Session::finishBandidaAction() {
    phase_ = TurnPhase::Ready;
    if (extraPlays_ > 0 && !currentPlayer().hand.isEmpty() && handHasMove())
        return;
    extraPlays_ = 0;
    auto &player = players_[turnOwner_];
    drawRemaining_ = pendingRefill_;
    pendingRefill_ = 0;
    if (player.brokenTool) {
        drawRemaining_ = player.hand.isEmpty() ? 3 : 0;
        if (player.hand.isEmpty())
            player.brokenTool = false;
    }
    resumeDraw();
}

void Session::resumeDraw() {
    currentPlayer_ = turnOwner_;
    phase_ = TurnPhase::Ready;
    while (drawRemaining_ > 0 && !deck_.isEmpty()) {
        const int id = deck_.takeFirst();
        players_[turnOwner_].hand.append(id);
        const auto effect = catalog_->card(id).effect;
        if (effect == CardEffect::AlarmHand || effect == CardEffect::AlarmDeck) {
            forcedCard_ = id;
            phase_ = TurnPhase::AlarmPlacement;
            if (!board_.canPlace(id)) {
                outcome_ = Outcome::Lost;
                outcomeReason_ = QStringLiteral("警报牌无法接入地道。");
            }
            return;
        }
        --drawRemaining_;
    }
    drawRemaining_ = 0;
    if (exchangeDraw_) {
        exchangeDraw_ = false;
        assessBandida();
        if (outcome_ == Outcome::Playing && handHasMove())
            return;
        ++exchangePasses_;
    }
    finishBandidaTurn();
}

void Session::finishBandidaTurn() {
    currentPlayer_ = turnOwner_;
    assessBandida();
    nextPlayer();
    turnOwner_ = currentPlayer_;
    if (outcome_ != Outcome::Playing)
        return;
    bool empty = true;
    for (const auto &player : players_)
        empty = empty && player.hand.isEmpty();
    if (empty) {
        outcome_ = Outcome::Lost;
        outcomeReason_ = QStringLiteral("所有玩家都没有手牌，无法继续。");
    }
}

bool Session::removeCards(const QVector<int> &ids, QString *error, QVector<int> *disconnected) {
    if (disconnected)
        disconnected->clear();
    if (phase_ != TurnPhase::MapRemoval || outcome_ != Outcome::Playing || ids.size() != mapCount_) {
        if (error)
            *error = QStringLiteral("请选择指定数量的卡牌。");
        return false;
    }
    const auto allowed = removableCards();
    for (int id : ids)
        if (!allowed.contains(id)) {
            if (error)
                *error = QStringLiteral("不能移除囚室或梯子。");
            return false;
        }
    if (!board_.remove(ids, error, disconnected))
        return false;
    discarded_ += ids;
    mapCount_ = 0;
    finishBandidaAction();
    record(QStringLiteral("地图移除 %1 张牌").arg(ids.size()));
    return true;
}

void Session::advanceDiscard() {
    while (discardCursor_ < players_.size() && players_.at(discardCursor_).hand.isEmpty())
        ++discardCursor_;
    if (discardCursor_ < players_.size())
        currentPlayer_ = discardCursor_;
    else
        resumeDraw();
}

bool Session::discardHand(int index, QString *error) {
    if (outcome_ != Outcome::Playing || phase_ != TurnPhase::AlarmDiscard || index < 0 ||
        index >= currentPlayer().hand.size()) {
        if (error)
            *error = QStringLiteral("当前不能弃牌。");
        return false;
    }
    discarded_.append(players_[currentPlayer_].hand.takeAt(index));
    ++discardCursor_;
    advanceDiscard();
    record(QStringLiteral("警报弃牌"));
    return true;
}

void Session::discardDeckAlarm() {
    QVector<int> protectedCards;
    int count = 0;
    while (count < 5 && !deck_.isEmpty()) {
        const int id = deck_.takeFirst();
        const auto effect = catalog_->card(id).effect;
        if (effect == CardEffect::Ladder || effect == CardEffect::Partner)
            protectedCards.append(id);
        else {
            discarded_.append(id);
            ++count;
        }
    }
    deck_ += protectedCards;
    std::mt19937 random(seed_ + turn_ + discarded_.size());
    std::shuffle(deck_.begin(), deck_.end(), random);
}
} // namespace bandido
