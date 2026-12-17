#include "core/catalog.h"
#include "core/board.h"
#include "core/session.h"
#include "core/bandida_rules.h"
#include "storage/save_repository.h"
#include "test_helpers.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QSet>

using namespace bandido;

class CoreTests : public QObject {
    Q_OBJECT
  private slots:
    void catalogDistribution();
    void rotations();
    void initialExits();
    void placementValidationIsAtomic();
    void matchingConnections();
    void closesAllExits();
    void deterministicSetup();
    void turnAndCardConservation();
    void exchangeRequiresBlockedHand();
    void blockedExchange();
    void exhaustedDeckAndLoss();
    void saveAndResume();
    void malformedSaveIsAtomic();
    void corruptedHistoryRejected();
    void failedWriteAndBadJson();
    void replayCheckpoints();
    void trappedExitRejected();
    void bandidaGoals();
};

void CoreTests::catalogDistribution() {
    const auto catalog = Catalog::loadDefault();
    QCOMPARE(catalog.cardIds().size(), 69);
    int basic = 0, ending = 0;
    for (const auto &definition : catalog.definitions().mid(0, 33)) {
        if (definition.count == 0)
            continue;
        if (definition.endTile) {
            ++ending;
            QCOMPARE(definition.count, 3);
        } else {
            ++basic;
            QCOMPARE(definition.count, 2);
        }
    }
    QCOMPARE(basic, 24);
    QCOMPARE(ending, 7);
    QCOMPARE(catalog.size(), 140);
    QVERIFY_EXCEPTION_THROWN(catalog.card(140), std::out_of_range);
    QVERIFY_EXCEPTION_THROWN(Catalog::fromJson("{}"), std::runtime_error);
}

void CoreTests::rotations() {
    const auto catalog = Catalog::loadDefault();
    for (const auto &definition : catalog.definitions()) {
        const auto &base = definition.shape;
        QCOMPARE(base.rotated(4).paths, base.paths);
        QCOMPARE(base.rotated(1).width, 3);
        QCOMPARE(base.rotated(1).height, 6);
        QCOMPARE(base.rotated(1).rotated(3).paths, base.paths);
    }
}

void CoreTests::initialExits() {
    const auto catalog = Catalog::loadDefault();
    Board board(&catalog);
    board.reset(5);
    QCOMPARE(board.exits().size(), 5);
    board.reset(6);
    QCOMPARE(board.exits().size(), 6);
}

void CoreTests::placementValidationIsAtomic() {
    const auto catalog = Catalog::loadDefault();
    Board board(&catalog);
    board.reset(5);
    QString error;
    QVERIFY(!board.place({0, {0, 0}, 0}, &error));
    QVERIFY(error.contains(QStringLiteral("重叠")));
    QVERIFY(!board.place({0, {1, 0}, 0}, &error));
    QVERIFY(!board.place({0, {60, 60}, 0}, &error));
    QCOMPARE(board.placements().size(), 1);
    QCOMPARE(board.exits().size(), 5);
}

void CoreTests::matchingConnections() {
    const auto catalog = Catalog::loadDefault();
    Board board(&catalog);
    board.reset(5);
    int straight = -1, closer = -1;
    for (int id : catalog.cardIds()) {
        if (catalog.card(id).id == "straight_h")
            straight = id;
        if (catalog.card(id).id == "straight_closer")
            closer = id;
    }
    QVERIFY(board.validate({straight, {6, 0}, 0}).isEmpty());
    QVERIFY(!board.validate({closer, {6, 0}, 0}).isEmpty());
    QVERIFY(board.place({closer, {6, 0}, 2}));
    QCOMPARE(board.exits().size(), 4);
    QVERIFY(!board.place({closer, {12, 0}, 0}));
}

void CoreTests::closesAllExits() {
    const auto catalog = Catalog::loadDefault();
    const auto session = test::winningSession(catalog);
    QCOMPARE(session.outcome(), Outcome::Won);
    QCOMPARE(session.board().exits().size(), 0);
    QVERIFY(session.deckSize() > 0);
}

void CoreTests::deterministicSetup() {
    const auto catalog = Catalog::loadDefault();
    Session first(catalog), second(catalog);
    first.start({"A", "B", "C", "D"}, 6, 2026);
    second.start({"A", "B", "C", "D"}, 6, 2026);
    QCOMPARE(first.toJson(), second.toJson());
    QCOMPARE(first.deckSize(), 57);
    QCOMPARE(first.players().size(), 4);
    for (const auto &player : first.players())
        QCOMPARE(player.hand.size(), 3);
}

void CoreTests::turnAndCardConservation() {
    const auto catalog = Catalog::loadDefault();
    Session session(catalog);
    session.start({"A", "B"}, 5, 42);
    const auto hand = session.currentPlayer().hand;
    auto move = session.board().legalPlacements(hand.first()).first();
    QVERIFY(session.play(0, move.origin, move.rotation));
    QCOMPARE(session.currentPlayerIndex(), 1);
    QCOMPARE(session.players().at(0).hand.size(), 3);
    QCOMPARE(session.deckSize(), 62);
    QCOMPARE(session.history().size(), 2);
    QSet<int> used;
    const auto json = session.toJson();
    for (const auto &id : json.value("deck").toArray())
        used.insert(id.toInt());
    for (const auto &player : session.players())
        for (int id : player.hand)
            used.insert(id);
    for (const auto &placement : session.board().placements())
        if (placement.instanceId >= 0)
            used.insert(placement.instanceId);
    QCOMPARE(used.size(), 69);
    const auto before = session.toJson();
    QVERIFY(!session.play(0, {0, 0}, 0));
    QCOMPARE(session.toJson(), before);
}

void CoreTests::exchangeRequiresBlockedHand() {
    const auto catalog = Catalog::loadDefault();
    Session session(catalog);
    session.start({"A"}, 5, 42);
    QVERIFY(session.handHasMove());
    const auto before = session.toJson();
    QVERIFY(!session.exchange());
    QCOMPARE(session.toJson(), before);
}

void CoreTests::blockedExchange() {
    const auto catalog = Catalog::loadDefault();
    bool found = false;
    const auto won = test::winningSession(catalog);
    for (const auto &event : won.history()) {
        Session session(catalog);
        QVERIFY(session.restore(event.toObject().value("state").toObject(), nullptr, false));
        if (session.outcome() != Outcome::Playing)
            continue;
        auto state = session.toJson(false);
        QVector<int> remaining = session.currentPlayer().hand;
        for (const auto &id : state.value("deck").toArray())
            remaining.append(id.toInt());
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
        QVERIFY(session.restore(state));
        QVERIFY(!session.handHasMove());
        const int turn = session.turn();
        const int deckSize = session.deckSize();
        QVERIFY(session.exchange());
        QCOMPARE(session.turn(), turn + 1);
        QCOMPARE(session.deckSize(), deckSize);
        QCOMPARE(session.currentPlayer().hand.size(), 3);
        Session restored(catalog);
        QVERIFY(restored.restore(session.toJson()));
        found = true;
        break;
    }
    QVERIFY2(found, "Closing tunnels must provide a blocked-hand fixture");
}

void CoreTests::exhaustedDeckAndLoss() {
    const auto catalog = Catalog::loadDefault();
    bool reachedEmpty = false, reachedLoss = false;
    for (int seed = 20; seed < 26; ++seed) {
        Session session(catalog);
        session.start({"A"}, 6, seed);
        for (int step = 0; step < 150 && session.outcome() == Outcome::Playing; ++step) {
            if (!session.handHasMove()) {
                QVERIFY(session.exchange());
                continue;
            }
            for (int index = 0; index < session.currentPlayer().hand.size(); ++index) {
                const auto moves = session.board().legalPlacements(session.currentPlayer().hand.at(index));
                if (moves.isEmpty())
                    continue;
                const auto move = moves.at((step * 7 + seed) % moves.size());
                const int oldSize = session.deckSize();
                QVERIFY(session.play(index, move.origin, move.rotation));
                if (oldSize == 0)
                    reachedEmpty = true;
                break;
            }
        }
        reachedLoss = reachedLoss || session.outcome() == Outcome::Lost;
        if (session.outcome() != Outcome::Playing)
            QVERIFY(!session.exchange());
    }
    QVERIFY(reachedEmpty);
    QVERIFY(reachedLoss);
}

void CoreTests::saveAndResume() {
    const auto catalog = Catalog::loadDefault();
    auto session = test::winningSession(catalog);
    session.addPlaySecond();
    QTemporaryDir directory;
    const auto path = directory.filePath(QStringLiteral("中文对局.json"));
    QString error;
    QVERIFY2(SaveRepository::save(path, session, &error), qPrintable(error));
    Session restored(catalog);
    QVERIFY2(SaveRepository::load(path, &restored, &error), qPrintable(error));
    QCOMPARE(restored.toJson(), session.toJson());
}

void CoreTests::malformedSaveIsAtomic() {
    const auto catalog = Catalog::loadDefault();
    Session session(catalog);
    session.start({"A"}, 5, 42);
    const auto before = session.toJson();
    auto invalid = before;
    auto deck = invalid.value("deck").toArray();
    deck[1] = deck[0];
    invalid["deck"] = deck;
    QVERIFY(!session.restore(invalid));
    QCOMPARE(session.toJson(), before);
    invalid = before;
    invalid["seed"] = -2;
    QVERIFY(!session.restore(invalid));
    QCOMPARE(session.toJson(), before);
    invalid = before;
    invalid["catalogHash"] = "wrong";
    QVERIFY(!session.restore(invalid));
    QCOMPARE(session.toJson(), before);
}

void CoreTests::corruptedHistoryRejected() {
    const auto catalog = Catalog::loadDefault();
    auto session = test::winningSession(catalog);
    auto invalid = session.toJson();
    auto history = invalid.value("history").toArray();
    history[0] = QJsonObject{{"state", QJsonObject{}}};
    invalid["history"] = history;
    QVERIFY(!session.restore(invalid));
}

void CoreTests::failedWriteAndBadJson() {
    const auto catalog = Catalog::loadDefault();
    Session session(catalog);
    session.start({"A"}, 5, 42);
    const auto before = session.toJson();
    QTemporaryDir directory;
    QVERIFY(!SaveRepository::save(directory.path(), session));
    const auto path = directory.filePath("invalid.json");
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("{broken");
    file.close();
    QVERIFY(!SaveRepository::load(path, &session));
    QCOMPARE(session.toJson(), before);
}

void CoreTests::replayCheckpoints() {
    const auto catalog = Catalog::loadDefault();
    const auto session = test::winningSession(catalog);
    for (const auto &event : session.history()) {
        Session replay(catalog);
        const auto snapshot = event.toObject().value("state").toObject();
        QVERIFY(replay.restore(snapshot, nullptr, false));
        QCOMPARE(replay.toJson(false), snapshot);
    }
}

void CoreTests::trappedExitRejected() {
    const auto catalog = Catalog::loadDefault();
    bool found = false;
    Session session(catalog);
    session.start({"A"}, 6, 27);
    for (int step = 0; step < 30 && session.outcome() == Outcome::Playing && !found; ++step) {
        for (int id : session.currentPlayer().hand) {
            for (int y = -15; y <= 15 && !found; y += 3)
                for (int x = -15; x <= 15 && !found; x += 3)
                    for (int rotation = 0; rotation < 4 && !found; ++rotation) {
                        Placement placement{id, {x, y}, rotation};
                        if (session.board().validate(placement, false).isEmpty() &&
                            session.board().validate(placement).contains(QStringLiteral("空隙")))
                            found = true;
                    }
        }
        if (found)
            break;
        bool placed = false;
        for (int index = 0; index < session.currentPlayer().hand.size(); ++index) {
            const auto moves = session.board().legalPlacements(session.currentPlayer().hand.at(index));
            if (moves.isEmpty())
                continue;
            const auto move = moves.at(step % moves.size());
            placed = session.play(index, move.origin, move.rotation);
            break;
        }
        if (!placed)
            session.exchange();
    }
    QVERIFY(found);
}

void CoreTests::bandidaGoals() {
    QCOMPARE(bandidaModes()[0].drawPileCards, 69);
    QCOMPARE(bandidaModes()[1].drawPileCards, 70);
    QCOMPARE(bandidaModes()[2].drawPileCards, 71);
    BandidaGoal goal;
    QCOMPARE(evaluateBandidaGoal(BandidaMode::Capture, goal), GoalResult::Playing);
    goal.ordinaryExits = 0;
    QCOMPARE(evaluateBandidaGoal(BandidaMode::Capture, goal), GoalResult::Won);
    QCOMPARE(evaluateBandidaGoal(BandidaMode::Escape, goal), GoalResult::Lost);
    goal.ladderPlaced = true;
    QCOMPARE(evaluateBandidaGoal(BandidaMode::Escape, goal), GoalResult::Lost);
    goal.ladderReachable = true;
    QCOMPARE(evaluateBandidaGoal(BandidaMode::Escape, goal), GoalResult::Won);
    QCOMPARE(evaluateBandidaGoal(BandidaMode::Lovers, goal), GoalResult::Lost);
    goal.bandidoPlaced = true;
    QCOMPARE(evaluateBandidaGoal(BandidaMode::Lovers, goal), GoalResult::Lost);
    goal.prisonersConnected = true;
    QCOMPARE(evaluateBandidaGoal(BandidaMode::Lovers, goal), GoalResult::Won);
    goal.ordinaryExits = 1;
    QCOMPARE(evaluateBandidaGoal(BandidaMode::Lovers, goal), GoalResult::Playing);
    goal.drawPileEmpty = true;
    QCOMPARE(evaluateBandidaGoal(BandidaMode::Lovers, goal), GoalResult::Lost);
}

QTEST_GUILESS_MAIN(CoreTests)
#include "core_tests.moc"
