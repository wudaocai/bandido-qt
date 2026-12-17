#include "core/session.h"
#include <QtTest>
#include <QSet>
#include <QFile>
#include <set>
#include <stdexcept>
using namespace bandido;

namespace {
QVector<int> effectCards(const Catalog &catalog, CardEffect effect) {
    QVector<int> ids;
    for (int id : catalog.bandidaCardIds())
        if (catalog.card(id).effect == effect)
            ids.append(id);
    return ids;
}
Session arranged(const Catalog &catalog, GameMode mode, QVector<int> first, QVector<int> draw = {},
                 int players = 1) {
    Session session(catalog);
    session.start(players == 1 ? QStringList{"A"} : QStringList{"A", "B"}, 5, 42, mode);
    auto json = session.toJson(false);
    QVector<int> all;
    for (const auto &entry : json["players"].toArray())
        for (const auto &id : entry.toObject()["hand"].toArray())
            all.append(id.toInt());
    for (const auto &id : json["deck"].toArray())
        all.append(id.toInt());
    std::sort(all.begin(), all.end());
    QVector<int> order = first;
    for (int id : draw)
        if (!order.contains(id))
            order.append(id);
    for (int id : all)
        if (!order.contains(id))
            order.append(id);
    QJsonArray hands, deck;
    for (int player = 0; player < players; ++player) {
        QJsonArray hand;
        for (int i = 0; i < 3; ++i)
            hand.append(order.at(player * 3 + i));
        hands.append(QJsonObject{{"name", player == 0 ? "A" : "B"}, {"hand", hand}});
    }
    for (int i = players * 3; i < order.size(); ++i)
        deck.append(order.at(i));
    json["players"] = hands;
    json["deck"] = deck;
    json["history"] = QJsonArray{QJsonObject{{"label", "Fixture"}, {"state", json}}};
    QString error;
    if (!session.restore(json, &error))
        throw std::runtime_error(error.toStdString());
    return session;
}
bool playIndex(Session &session, int index, int side = 6) {
    const auto moves = session.board().legalPlacements(session.currentPlayer().hand.at(index), side);
    if (moves.isEmpty())
        return false;
    return session.play(index, moves.first().origin, moves.first().rotation, nullptr, side);
}
QVector<int> mapGroup(const Session &session) {
    const auto ids = session.removableCards();
    const int count = session.mapCount();
    for (int a = 0; a < ids.size(); ++a)
        for (int b = (count > 1 ? a + 1 : a); b < ids.size(); ++b)
            for (int c = (count > 2 ? b + 1 : b); c < ids.size(); ++c) {
                QVector<int> group{ids.at(a)};
                if (count > 1)
                    group.append(ids.at(b));
                if (count > 2)
                    group.append(ids.at(c));
                auto board = session.board();
                if (board.remove(group))
                    return group;
                if (count < 3)
                    break;
            }
    return {};
}

QSet<int> disconnectedByCells(const Board &board, const QVector<int> &removed) {
    std::map<Cell, int> tunnels;
    std::set<Cell> visited;
    QVector<Cell> queue;
    QSet<int> disconnected;
    for (const auto &p : board.placements()) {
        if (removed.contains(p.instanceId))
            continue;
        disconnected.insert(p.instanceId);
        const auto shape = board.shape(p);
        for (int y = 0; y < shape.height; ++y)
            for (int x = 0; x < shape.width; ++x)
                if (shape.path(x, y)) {
                    const Cell cell = p.origin + Cell{x, y};
                    tunnels.emplace(cell, p.instanceId);
                    if (p.instanceId == -1) {
                        visited.insert(cell);
                        queue.append(cell);
                    }
                }
    }
    for (int i = 0; i < queue.size(); ++i) {
        const auto cell = queue.at(i);
        disconnected.remove(tunnels.at(cell));
        for (Cell direction : {Cell{0, -1}, Cell{1, 0}, Cell{0, 1}, Cell{-1, 0}}) {
            const auto next = cell + direction;
            if (tunnels.count(next) && visited.insert(next).second)
                queue.append(next);
        }
    }
    return disconnected;
}
} // namespace

class BandidaTests : public QObject {
    Q_OBJECT
  private slots:
    void distributionAndSetup();
    void backpackAndBrokenTool();
    void dynamiteAndNestedDynamite();
    void bottleRound();
    void alarmHandAndPendingSave();
    void alarmDeckProtectsTargets();
    void mapRemovalAndAtomicFailure();
    void mapDisconnectedBoundaryReported();
    void mapRemovalExhaustiveCellOracle();
    void threeActualVictories();
    void malformedPendingState();
    void randomizedGamesAndConservation();
};

void BandidaTests::distributionAndSetup() {
    const auto catalog = Catalog::loadDefault();
    QCOMPARE(catalog.bandidaCardIds().size(), 71);
    QCOMPARE(effectCards(catalog, CardEffect::None).size(), 57);
    for (int effect = 1; effect <= 5; ++effect)
        QCOMPARE(effectCards(catalog, static_cast<CardEffect>(effect)).size(), 2);
    for (int m = 1; m <= 3; ++m)
        for (int seed = 0; seed < 20; ++seed) {
            Session s(catalog);
            s.start({"A", "B", "C", "D"}, 6, seed, static_cast<GameMode>(m));
            QCOMPARE(s.deckSize() + 12, 68 + m);
            QCOMPARE(s.board().placements().size(), 1);
            int partners = 0;
            for (const auto &id : s.toJson(false)["deck"].toArray())
                partners += catalog.card(id.toInt()).effect == CardEffect::Partner;
            for (const auto &player : s.players())
                for (int id : player.hand) {
                    partners += catalog.card(id).effect == CardEffect::Partner;
                    QVERIFY(catalog.card(id).effect != CardEffect::AlarmHand);
                    QVERIFY(catalog.card(id).effect != CardEffect::AlarmDeck);
                }
            QCOMPARE(partners, m == 3 ? 1 : 0);
            Session restored(catalog);
            QVERIFY(restored.restore(s.toJson()));
            QCOMPARE(restored.toJson(), s.toJson());
        }
}
void BandidaTests::backpackAndBrokenTool() {
    const auto c = Catalog::loadDefault();
    const auto normal = effectCards(c, CardEffect::None);
    auto s =
        arranged(c, GameMode::Capture, {effectCards(c, CardEffect::Backpack).first(), normal[0], normal[1]});
    const int deck = s.deckSize();
    QVERIFY(playIndex(s, 0));
    QCOMPARE(s.currentPlayer().hand.size(), 4);
    QCOMPARE(s.deckSize(), deck - 2);
    s = arranged(c, GameMode::Capture,
                 {effectCards(c, CardEffect::BrokenTool).first(), normal[0], normal[1]});
    const int before = s.deckSize();
    QVERIFY(playIndex(s, 0));
    QVERIFY(s.currentPlayer().brokenTool);
    QCOMPARE(s.deckSize(), before);
    QVERIFY(playIndex(s, 0));
    QCOMPARE(s.currentPlayer().hand.size(), 1);
    QCOMPARE(s.deckSize(), before);
    QVERIFY(playIndex(s, 0));
    QCOMPARE(s.currentPlayer().hand.size(), 3);
    QVERIFY(!s.currentPlayer().brokenTool);
    QCOMPARE(s.deckSize(), before - 3);
}
void BandidaTests::dynamiteAndNestedDynamite() {
    const auto c = Catalog::loadDefault();
    const auto normal = effectCards(c, CardEffect::None);
    const auto dynamite = effectCards(c, CardEffect::Dynamite);
    auto s = arranged(c, GameMode::Capture, {dynamite[0], normal[0], normal[1]});
    const int deck = s.deckSize();
    QVERIFY(playIndex(s, 0));
    QCOMPARE(s.turn(), 1);
    QCOMPARE(s.deckSize(), deck);
    QCOMPARE(s.currentPlayer().hand.size(), 2);
    QVERIFY(playIndex(s, 0));
    QCOMPARE(s.turn(), 2);
    QCOMPARE(s.deckSize(), deck - 2);
    QCOMPARE(s.currentPlayer().hand.size(), 3);
    s = arranged(c, GameMode::Capture, {dynamite[0], dynamite[1], normal[0]});
    QVERIFY(playIndex(s, 0));
    QVERIFY(playIndex(s, 0));
    QCOMPARE(s.turn(), 1);
    QVERIFY(playIndex(s, 0));
    QCOMPARE(s.turn(), 2);
    QCOMPARE(s.currentPlayer().hand.size(), 3);
}
void BandidaTests::bottleRound() {
    const auto c = Catalog::loadDefault();
    const auto n = effectCards(c, CardEffect::None);
    auto s = arranged(c, GameMode::Capture,
                      {effectCards(c, CardEffect::Bottle)[0], n[0], n[1], n[2], n[3], n[4]}, {}, 2);
    QVERIFY(playIndex(s, 0));
    QVERIFY(s.silentRound());
    QCOMPARE(s.currentPlayerIndex(), 1);
    QVERIFY(playIndex(s, 0));
    QVERIFY(s.silentRound());
    QCOMPARE(s.currentPlayerIndex(), 0);
    QVERIFY(playIndex(s, 0));
    QVERIFY(!s.silentRound());
}
void BandidaTests::alarmHandAndPendingSave() {
    const auto c = Catalog::loadDefault();
    const auto n = effectCards(c, CardEffect::None);
    const int alarm = effectCards(c, CardEffect::AlarmHand)[0];
    auto s = arranged(c, GameMode::Escape, {n[0], n[1], n[2], n[3], n[4], n[5]}, {alarm, n[6]}, 2);
    QVERIFY(playIndex(s, 0));
    QCOMPARE(s.phase(), TurnPhase::AlarmPlacement);
    QCOMPARE(s.turn(), 1);
    QCOMPARE(s.forcedCard(), alarm);
    QVERIFY(!playIndex(s, 0));
    auto roundTrip = [&] {
        Session saved(c);
        QString error;
        QVERIFY2(saved.restore(s.toJson(), &error), qPrintable(error));
        QCOMPARE(saved.toJson(), s.toJson());
        s = saved;
    };
    roundTrip();
    QVERIFY(playIndex(s, s.currentPlayer().hand.indexOf(alarm)));
    QCOMPARE(s.phase(), TurnPhase::AlarmDiscard);
    roundTrip();
    QVERIFY(s.discardHand(0));
    QCOMPARE(s.currentPlayerIndex(), 1);
    roundTrip();
    QVERIFY(s.discardHand(1));
    QCOMPARE(s.phase(), TurnPhase::Ready);
    QCOMPARE(s.players()[0].hand.size(), 2);
    QCOMPARE(s.players()[1].hand.size(), 2);
    QCOMPARE(s.discarded().size(), 2);
    QCOMPARE(s.turn(), 2);
    roundTrip();
}
void BandidaTests::alarmDeckProtectsTargets() {
    const auto c = Catalog::loadDefault();
    const auto n = effectCards(c, CardEffect::None);
    const int ladder = effectCards(c, CardEffect::Ladder)[0],
              partner = effectCards(c, CardEffect::Partner)[0],
              alarm = effectCards(c, CardEffect::AlarmDeck)[0];
    auto s = arranged(c, GameMode::Lovers, {n[0], n[1], n[2]},
                      {alarm, ladder, partner, n[3], n[4], n[5], n[6], n[7], n[8]});
    const int deck = s.deckSize();
    QVERIFY(playIndex(s, 0));
    QCOMPARE(s.phase(), TurnPhase::AlarmPlacement);
    QVERIFY(playIndex(s, s.currentPlayer().hand.indexOf(alarm)));
    QCOMPARE(s.discarded().size(), 5);
    QVERIFY(!s.discarded().contains(ladder));
    QVERIFY(!s.discarded().contains(partner));
    QCOMPARE(s.deckSize(), deck - 7);
    Session restored(c);
    QString error;
    QVERIFY2(restored.restore(s.toJson(), &error), qPrintable(error));
}
void BandidaTests::mapRemovalAndAtomicFailure() {
    const auto c = Catalog::loadDefault();
    const auto n = effectCards(c, CardEffect::None);
    auto s = arranged(c, GameMode::Capture, {n[0], n[1], effectCards(c, CardEffect::Map)[0]});
    QVERIFY(playIndex(s, 0));
    QVERIFY(playIndex(s, 0));
    QVERIFY(playIndex(s, 0));
    QCOMPARE(s.phase(), TurnPhase::MapRemoval);
    QCOMPARE(s.mapCount(), 3);
    const auto before = s.toJson();
    QVERIFY(!s.removeCards({-1, 100, 101}));
    QCOMPARE(s.toJson(), before);
    Session restored(c);
    QVERIFY(restored.restore(before));
    const auto group = mapGroup(s);
    QCOMPARE(group.size(), 3);
    QVERIFY(s.removeCards(group));
    QCOMPARE(s.board().placements().size(), 1);
    QCOMPARE(s.discarded().size(), 3);
    QVERIFY(restored.removeCards(group));
    QCOMPARE(s.toJson(), restored.toJson());
}
void BandidaTests::mapDisconnectedBoundaryReported() {
    QFile file(QFINDTESTDATA("fixtures/map-touching-boundary.json"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto json = QJsonDocument::fromJson(file.readAll()).object();
    const auto catalog = Catalog::loadDefault();
    Session session(catalog);
    QString error;
    QVERIFY2(session.restore(json, &error), qPrintable(error));
    QCOMPARE(session.phase(), TurnPhase::MapRemoval);
    const QVector<int> selected{132, 136, 125};
    const QSet<int> expected{75, 94, 106, 108, 117, 127};
    const auto before = session.toJson();
    QVector<int> disconnected;
    QVERIFY(!session.removeCards(selected, &error, &disconnected));
    QCOMPARE(session.toJson(), before);
    QCOMPARE(QSet<int>(disconnected.cbegin(), disconnected.cend()), expected);
    QCOMPARE(disconnectedByCells(session.board(), selected), expected);
    QVERIFY2(error.contains('6'), qPrintable(error));
    QVector<int> legal{106, 125, 132};
    do {
        Session candidate(catalog);
        QVERIFY2(candidate.restore(before, &error), qPrintable(error));
        QVERIFY2(candidate.removeCards(legal, &error, &disconnected), qPrintable(error));
        QVERIFY(disconnected.isEmpty());
        Session restored(catalog);
        QVERIFY2(restored.restore(candidate.toJson(), &error), qPrintable(error));
        QCOMPARE(restored.toJson(), candidate.toJson());
    } while (std::next_permutation(legal.begin(), legal.end()));
}

void BandidaTests::mapRemovalExhaustiveCellOracle() {
    QFile file(QFINDTESTDATA("fixtures/map-touching-boundary.json"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto catalog = Catalog::loadDefault();
    Session session(catalog);
    QVERIFY(session.restore(QJsonDocument::fromJson(file.readAll()).object()));
    const auto ids = session.removableCards();
    int checked = 0;
    for (int a = 0; a < ids.size(); ++a)
        for (int b = a + 1; b < ids.size(); ++b)
            for (int c = b + 1; c < ids.size(); ++c) {
                const QVector<int> group{ids[a], ids[b], ids[c]};
                const auto expected = disconnectedByCells(session.board(), group);
                auto candidate = session.board();
                QString error;
                QVector<int> disconnected;
                const bool removed = candidate.remove(group, &error, &disconnected);
                QVERIFY2(removed == expected.isEmpty(), qPrintable(QString("Removal %1,%2,%3: %4")
                                                                       .arg(group[0])
                                                                       .arg(group[1])
                                                                       .arg(group[2])
                                                                       .arg(error)));
                QCOMPARE(QSet<int>(disconnected.cbegin(), disconnected.cend()), expected);
                ++checked;
            }
    QCOMPARE(checked, 1540);
    qInfo("Checked all %d three-card combinations against cell flood fill", checked);
}

void BandidaTests::threeActualVictories() {
    const auto c = Catalog::loadDefault();
    QVector<int> closers;
    for (int id : c.bandidaCardIds()) {
        const auto key = c.card(id).id;
        if (key == "bandida_straight_closer" || key == "bandida_l_corner_closer" ||
            key == "bandida_l_corner_closer_reverse")
            closers.append(id);
    }
    for (int m = 1; m <= 3; ++m) {
        QVector<int> first;
        if (m == 3)
            first.append(effectCards(c, CardEffect::Partner)[0]);
        if (m >= 2)
            first.append(effectCards(c, CardEffect::Ladder)[0]);
        first += closers;
        auto s = arranged(c, static_cast<GameMode>(m), first);
        for (int step = 0; step < 20 && s.outcome() == Outcome::Playing; ++step) {
            bool played = false;
            for (int index = 0; index < s.currentPlayer().hand.size() && !played; ++index)
                played = playIndex(s, index, m == 3 ? 5 : 6);
            if (!played)
                QVERIFY2(
                    s.exchange(),
                    qPrintable(
                        QString("mode %1 step %2 exits %3").arg(m).arg(step).arg(s.board().exits().size())));
        }
        QCOMPARE(s.outcome(), Outcome::Won);
        QCOMPARE(s.board().exits().size(), 0);
        Session restored(c);
        QString error;
        QVERIFY2(restored.restore(s.toJson(), &error), qPrintable(error));
    }
}
void BandidaTests::malformedPendingState() {
    const auto c = Catalog::loadDefault();
    Session s(c);
    s.start({"A"}, 5, 9, GameMode::Escape);
    const auto before = s.toJson();
    auto bad = before;
    bad["forcedCard"] = 5;
    QVERIFY(!s.restore(bad));
    QCOMPARE(s.toJson(), before);
    bad = before;
    bad["mode"] = 1;
    QVERIFY(!s.restore(bad));
    QCOMPARE(s.toJson(), before);
    bad = before;
    bad["drawRemaining"] = -1;
    QVERIFY(!s.restore(bad));
    QCOMPARE(s.toJson(), before);
}
void BandidaTests::randomizedGamesAndConservation() {
    const auto c = Catalog::loadDefault();
    QSet<int> phases, effects;
    for (int m = 1; m <= 3; ++m)
        for (int seed = 0; seed < 8; ++seed) {
            Session s(c);
            s.start({"A", "B"}, seed % 2 ? 5 : 6, seed, static_cast<GameMode>(m));
            for (int step = 0; step < 260 && s.outcome() == Outcome::Playing; ++step) {
                phases.insert(static_cast<int>(s.phase()));
                if (s.phase() == TurnPhase::MapRemoval) {
                    const auto group = mapGroup(s);
                    QVERIFY(!group.isEmpty());
                    QVERIFY(s.removeCards(group));
                } else if (s.phase() == TurnPhase::AlarmDiscard)
                    QVERIFY(s.discardHand(0));
                else {
                    bool played = false;
                    for (int i = 0; i < s.currentPlayer().hand.size() && !played; ++i) {
                        const int id = s.currentPlayer().hand[i];
                        if (s.phase() == TurnPhase::AlarmPlacement && id != s.forcedCard())
                            continue;
                        played = playIndex(s, i);
                        if (played)
                            effects.insert(static_cast<int>(c.card(id).effect));
                    }
                    if (!played)
                        QVERIFY(s.exchange());
                }
                if (step % 11 == 0) {
                    Session restored(c);
                    QString error;
                    QVERIFY2(restored.restore(s.toJson(false), &error, false), qPrintable(error));
                    QCOMPARE(restored.toJson(false), s.toJson(false));
                }
            }
            QVERIFY(s.outcome() != Outcome::Playing);
            Session restored(c);
            QString error;
            QVERIFY2(restored.restore(s.toJson(), &error), qPrintable(error));
        }
    QCOMPARE(phases.size(), 4);
    QVERIFY(effects.contains(6));
    QVERIFY(effects.contains(7));
    QVERIFY(effects.contains(4));
}
QTEST_GUILESS_MAIN(BandidaTests)
#include "bandida_tests.moc"
