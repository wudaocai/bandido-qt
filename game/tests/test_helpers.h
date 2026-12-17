#pragma once
#include "core/session.h"
#include <stdexcept>

namespace bandido::test {
inline QVector<int> singleClosers(const Catalog &catalog) {
    QVector<int> result;
    for (int id : catalog.cardIds()) {
        const auto name = catalog.card(id).id;
        if (name == "straight_closer" || name == "l_corner_closer" || name == "l_corner_closer_reverse")
            result.append(id);
    }
    return result;
}

inline QJsonObject withOrderedCards(const Catalog &catalog, const QVector<int> &first) {
    Session session(catalog);
    session.start({QStringLiteral("测试玩家")}, 5, 1);
    auto state = session.toJson(false);
    QVector<int> order = first;
    for (int id : catalog.cardIds())
        if (!order.contains(id))
            order.append(id);
    QJsonArray hand, deck;
    for (int index = 0; index < order.size(); ++index)
        (index < 3 ? hand : deck).append(order.at(index));
    state.insert("players", QJsonArray{QJsonObject{{"name", QStringLiteral("测试玩家")}, {"hand", hand}}});
    state.insert("deck", deck);
    state.insert("history", QJsonArray{QJsonObject{{"label", "Fixture start"}, {"state", state}}});
    return state;
}

inline Session winningSession(const Catalog &catalog) {
    Session session(catalog);
    QString error;
    if (!session.restore(withOrderedCards(catalog, singleClosers(catalog)), &error))
        throw std::runtime_error(error.toStdString());
    for (int step = 0; step < 9 && session.outcome() == Outcome::Playing; ++step) {
        bool placed = false;
        for (int index = 0; index < session.currentPlayer().hand.size() && !placed; ++index) {
            const auto moves = session.board().legalPlacements(session.currentPlayer().hand.at(index));
            if (!moves.isEmpty()) {
                const auto &move = moves.first();
                placed = session.play(index, move.origin, move.rotation);
            }
        }
        if (!placed)
            throw std::runtime_error("Winning fixture has no placement");
    }
    if (session.outcome() != Outcome::Won)
        throw std::runtime_error("Winning fixture did not close all exits");
    return session;
}

inline Session blockedSession(const Catalog &catalog) {
    const auto won = winningSession(catalog);
    for (const auto &event : won.history()) {
        Session session(catalog);
        if (!session.restore(event.toObject().value("state").toObject(), nullptr, false) ||
            session.outcome() != Outcome::Playing)
            continue;
        auto state = session.toJson(false);
        QVector<int> remaining = session.currentPlayer().hand;
        for (const auto &entry : state["deck"].toArray())
            remaining.append(entry.toInt());
        QJsonArray blocked, deck;
        for (int id : remaining) {
            if (blocked.size() < 3 && !session.board().canPlace(id))
                blocked.append(id);
            else
                deck.append(id);
        }
        if (blocked.size() != 3)
            continue;
        state["players"] = QJsonArray{QJsonObject{{"name", "A"}, {"hand", blocked}}};
        state["deck"] = deck;
        state["history"] = QJsonArray{QJsonObject{{"label", "Blocked fixture"}, {"state", state}}};
        if (session.restore(state))
            return session;
    }
    throw std::runtime_error("No blocked fixture");
}

inline QVector<int> removalGroup(const Session &session) {
    const auto ids = session.removableCards();
    const int count = session.mapCount();
    for (int a = 0; a < ids.size(); ++a)
        for (int b = (count > 1 ? a + 1 : a); b < ids.size(); ++b)
            for (int c = (count > 2 ? b + 1 : b); c < ids.size(); ++c) {
                QVector<int> group{ids[a]};
                if (count > 1)
                    group.append(ids[b]);
                if (count > 2)
                    group.append(ids[c]);
                auto board = session.board();
                if (board.remove(group))
                    return group;
                if (count < 3)
                    break;
            }
    return {};
}

inline Session bandidaPending(const Catalog &catalog, TurnPhase phase, CardEffect effect = CardEffect::None) {
    for (int seed = 0; seed < 20; ++seed) {
        Session session(catalog);
        session.start({"A"}, 5, seed, GameMode::Escape);
        for (int step = 0; step < 100 && session.outcome() == Outcome::Playing; ++step) {
            if (session.phase() == phase &&
                (effect == CardEffect::None ||
                 (session.forcedCard() >= 0 && catalog.card(session.forcedCard()).effect == effect)))
                return session;
            if (session.phase() == TurnPhase::MapRemoval) {
                if (!session.removeCards(removalGroup(session)))
                    break;
            } else if (session.phase() == TurnPhase::AlarmDiscard)
                session.discardHand(0);
            else {
                bool played = false;
                for (int i = 0; i < session.currentPlayer().hand.size() && !played; ++i) {
                    const int id = session.currentPlayer().hand[i];
                    if (session.phase() == TurnPhase::AlarmPlacement && id != session.forcedCard())
                        continue;
                    const auto moves = session.board().legalPlacements(id);
                    if (!moves.isEmpty())
                        played = session.play(i, moves.first().origin, moves.first().rotation);
                }
                if (!played && !session.exchange())
                    break;
            }
        }
    }
    throw std::runtime_error("No Bandida pending fixture");
}
} // namespace bandido::test
