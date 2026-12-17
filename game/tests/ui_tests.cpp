#include "ui/main_window.h"
#include "ui/board_view.h"
#include "storage/save_repository.h"
#include "test_helpers.h"
#include <QtTest>
#include <QPushButton>
#include <QToolButton>
#include <QSpinBox>
#include <QLabel>
#include <QTemporaryDir>
#include <QWheelEvent>
#include <QScrollBar>
#include <QElapsedTimer>
#include <QDialog>
#include <QAction>
#include <QDir>
#include <QCheckBox>
#include <QLineEdit>
#include <QTimer>
#include <QHelpEvent>
#include <QToolTip>
#include "ui/card_motion.h"
#include "ui/table_widgets.h"
#include "ui/scene_effects.h"
#include "ui/menu_ambience.h"
#include "ui/embedded_dialog.h"
#include <QStackedWidget>

using namespace bandido;
namespace {
QPoint placementPoint(MainWindow &window, const Placement &move) {
    const auto shape = window.session().board().shape(move);
    return window.findChild<BoardView *>("boardView")
        ->mapFromScene(
            QPointF((move.origin.x + shape.width / 2.0) * 24, (move.origin.y + shape.height / 2.0) * 24));
}
void capture(QWidget *widget, const QString &name) {
    const auto directory = qEnvironmentVariable("BANDIDO_REVIEW_DIR");
    if (directory.isEmpty())
        return;
    QDir().mkpath(directory);
    widget->grab().save(directory + '/' + name + ".png");
}
} // namespace

class UiTests : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() { QApplication::setFont(QFont("Microsoft YaHei", 10)); }
    void menuStartsGame();
    void selectRotateAndCommit();
    void illegalPlacementRejected();
    void hotseatConcealsHands();
    void saveAndReload();
    void resultAndHome();
    void artAvailable();
    void skillCardToolTips();
    void cardBodyGeometry();
    void dragCommitsLegalDrop();
    void zoomAndKeyboard();
    void sustainedPlay();
    void introNavigationAndCancel();
    void animatedOpeningAndRefill();
    void animationInterruption();
    void multiplayerAnimationPrivacy();
    void reducedMotionAndWindowResize();
    void graphicalMenuAndDragEasing();
    void bandidaModesPlayable();
    void rotatedDragDrop();
    void dragAfterAnimatedLoad();
    void fanHandAndAutomaticExchange();
    void bandidaForcedActions();
    void mapAfterBrokenTool_data();
    void mapAfterBrokenTool();
    void mapDisconnectedBoundary();
    void livingMenu();
    void discardMotion();
    void edgeCameraKeepsPlacement();
    void menuClickAndWind();
    void titleBurstsWeeds();
    void cameraChangeBeforeDrag();
    void embeddedPanelsAndBounce();
};

void UiTests::menuStartsGame() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    QTest::qWait(40);
    QTest::mouseClick(window.findChild<QPushButton *>("startGameButton"), Qt::LeftButton);
    QVERIFY(!window.session().started());
    auto *intro = window.findChild<QDialog *>("rulesDialog");
    QVERIFY(intro);
    QTest::mouseClick(intro->findChild<QPushButton *>("skipIntroButton"), Qt::LeftButton);
    QVERIFY(window.session().started());
    QCOMPARE(window.session().deckSize(), 66);
    QCOMPARE(window.session().board().exits().size(), 5);
}

void UiTests::selectRotateAndCommit() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    window.beginGame({"A"}, 5, 42);
    QTest::qWait(40);
    const auto move =
        window.session().board().legalPlacements(window.session().currentPlayer().hand.first()).first();
    QTest::mouseClick(window.findChild<QToolButton *>("handCard0"), Qt::LeftButton);
    QTest::qWait(10);
    for (int turn = 0; turn < move.rotation; ++turn) {
        QTest::mouseClick(window.findChild<QPushButton *>("rotateButton"), Qt::LeftButton);
        QTest::qWait(10);
    }
    auto *view = window.findChild<BoardView *>("boardView");
    const QPoint point = placementPoint(window, move);
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, point);
    auto *confirm = window.findChild<QPushButton *>("confirmButton");
    QVERIFY(confirm->width() >= 110);
    QVERIFY(confirm->isEnabled());
    QTest::mouseClick(confirm, Qt::LeftButton);
    QCOMPARE(window.session().board().placements().size(), 2);
    QCOMPARE(window.session().deckSize(), 65);
}

void UiTests::illegalPlacementRejected() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    window.beginGame({"A"}, 5, 42);
    QTest::qWait(40);
    QTest::mouseClick(window.findChild<QToolButton *>("handCard0"), Qt::LeftButton);
    auto *view = window.findChild<BoardView *>("boardView");
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, view->mapFromScene(QPointF(1, 1)));
    QVERIFY(!window.findChild<QPushButton *>("confirmButton")->isEnabled());
    QCOMPARE(window.session().board().placements().size(), 1);
}

void UiTests::hotseatConcealsHands() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    window.beginGame({"A", "B"}, 5, 42);
    QTest::qWait(30);
    auto *reveal = window.findChild<QPushButton *>("revealHandButton");
    QVERIFY(reveal->isVisible());
    QVERIFY(!window.findChild<QToolButton *>("handCard0")->isVisible());
    QTest::mouseClick(reveal, Qt::LeftButton);
    QTest::qWait(10);
    QVERIFY(window.findChild<QToolButton *>("handCard0")->isVisible());
    const auto move =
        window.session().board().legalPlacements(window.session().currentPlayer().hand.first()).first();
    QTest::mouseClick(window.findChild<QToolButton *>("handCard0"), Qt::LeftButton);
    QTest::qWait(10);
    for (int turn = 0; turn < move.rotation; ++turn) {
        QTest::mouseClick(window.findChild<QPushButton *>("rotateButton"), Qt::LeftButton);
        QTest::qWait(10);
    }
    auto *view = window.findChild<BoardView *>("boardView");
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, placementPoint(window, move));
    QTest::mouseClick(window.findChild<QPushButton *>("confirmButton"), Qt::LeftButton);
    QTest::qWait(10);
    QCOMPARE(window.session().currentPlayerIndex(), 1);
    QVERIFY(reveal->isVisible());
    QVERIFY(!window.findChild<QToolButton *>("handCard0")->isVisible());
}

void UiTests::saveAndReload() {
    MainWindow window(false);
    window.beginGame({"A"}, 6, 73);
    QTemporaryDir directory;
    const QString path = directory.filePath(QStringLiteral("中文存档.json"));
    const auto before = window.session().toJson();
    QVERIFY(window.saveToPath(path));
    window.beginGame({"B"}, 5, 41);
    QVERIFY(window.loadFromPath(path));
    QCOMPARE(window.session().toJson(), before);
}

void UiTests::resultAndHome() {
    const auto catalog = Catalog::loadDefault();
    const auto won = test::winningSession(catalog);
    QTemporaryDir directory;
    const auto path = directory.filePath("won.json");
    QVERIFY(SaveRepository::save(path, won));
    MainWindow window(false);
    window.show();
    QVERIFY(window.loadFromPath(path));
    QVERIFY(!window.findChild<QPushButton *>("replayButton"));
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 3500);
    QTest::qWait(320);
    auto *home = window.findChild<QPushButton *>("resultHomeButton");
    QVERIFY(home->isVisible());
    QVERIFY(window.findChild<QPushButton *>("againButton")->isVisible());
    QCOMPARE(window.session().toJson(), won.toJson());
    capture(&window, "victory-locked");
    QTest::mouseClick(home, Qt::LeftButton);
    QVERIFY(window.findChild<SceneSlide *>("sceneSlide")->busy());
    QTest::qWait(220);
    capture(&window, "home-slide");
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 1000);
    QVERIFY(window.findChild<QPushButton *>("startGameButton")->isVisible());
    QVERIFY(!window.findChild<QPushButton *>("resultHomeButton")->isVisible());
}

void UiTests::artAvailable() {
    CardArt art;
    const auto starterCatalog = Catalog::loadDefault();
    const auto starter = art.face(starterCatalog.definition(starterCatalog.indexOf("start_5"))).toImage();
    QCOMPARE(starter.pixelColor(360, 175), QColor("#35231f"));
    for (const auto &path : {"ui/menu_midground_v5.png", "ui/menu_cacti_v5.png", "ui/menu_ground_v5.png",
                             "ui/menu_characters_v5.png", "ui/tumbleweed_v6.png"})
        QVERIFY2(!art.image(QString::fromLatin1(path)).isNull(), path);
    QVERIFY(!QPixmap(":/bandido/ui/button_frame_v5.png").isNull());
    QVERIFY(!QPixmap(":/bandido/ui/embedded_panel_v6.png").isNull());
    QVERIFY(art.image("ui/menu_characters_v5.png").hasAlphaChannel());
    const auto catalog = Catalog::loadDefault();
    for (const auto &definition : catalog.definitions())
        for (int rotation = 0; rotation < 4; ++rotation) {
            const auto face = art.face(definition, rotation);
            QVERIFY(!face.isNull());
            QCOMPARE(face.width() > face.height(), rotation % 2 == 0);
        }
}

void UiTests::skillCardToolTips() {
    const auto catalog = Catalog::loadDefault();
    CardArt art;
    BoardView sampleView(art);
    for (int effect = 1; effect <= static_cast<int>(CardEffect::Partner); ++effect) {
        int id = -1;
        for (int candidate : catalog.bandidaCardIds())
            if (catalog.card(candidate).effect == static_cast<CardEffect>(effect)) {
                id = candidate;
                break;
            }
        QVERIFY(id >= 0);
        Board board(&catalog);
        board.reset(5, true);
        const auto moves = board.legalPlacements(id);
        QVERIFY(!moves.isEmpty());
        const auto move = moves.first();
        QVERIFY(board.place(move));
        QCOMPARE(board.cardInfo(move).effect, static_cast<CardEffect>(effect));
        const auto tip = cardToolTip(catalog.card(id));
        QVERIFY(tip.size() > catalog.card(id).name.size());
        sampleView.showBoard(&board);
        bool found = false;
        for (auto *item : sampleView.scene()->items())
            if (item->toolTip() == tip)
                found = true;
        QVERIFY(found);
        sampleView.showBoard(nullptr);
    }

    Session pending(catalog);
    pending.start({"A"}, 5, 42, GameMode::Lovers);
    auto state = pending.toJson(false);
    QJsonArray hand, deck;
    for (auto effect : {CardEffect::Backpack, CardEffect::Map, CardEffect::Partner})
        for (int id : catalog.bandidaCardIds())
            if (catalog.card(id).effect == effect) {
                hand.append(id);
                break;
            }
    for (int id : catalog.bandidaCardIds())
        if (!hand.contains(id))
            deck.append(id);
    state["players"] = QJsonArray{QJsonObject{{"name", "A"}, {"hand", hand}}};
    state["deck"] = deck;
    state["history"] = QJsonArray{QJsonObject{{"label", "Tooltip fixture"}, {"state", state}}};
    QVERIFY(pending.restore(state));
    QTemporaryDir directory;
    const auto path = directory.filePath("tooltip.json");
    QVERIFY(SaveRepository::save(path, pending));
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    QVERIFY(window.loadFromPath(path));
    const bool native = QGuiApplication::platformName() == "windows";
    if (native) {
        window.raise();
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
    }
    QTest::qWait(40);
    auto showTip = [&](QWidget *owner, QPoint point, const QString &expected, const QString &name) {
        QTest::mouseMove(window.windowHandle(), window.mapFromGlobal(owner->mapToGlobal(point)));
        if (!native) {
            QHelpEvent hover(QEvent::ToolTip, point, owner->mapToGlobal(point));
            QApplication::sendEvent(owner, &hover);
        }
        QTRY_VERIFY_WITH_TIMEOUT(QToolTip::isVisible() && QToolTip::text() == expected, 3500);
        for (auto *widget : QApplication::allWidgets())
            if (widget->isVisible() && widget->windowType() == Qt::ToolTip)
                capture(widget, name);
        QToolTip::hideText();
        QTest::qWait(350);
    };
    auto *card = window.findChild<HandCard *>("handCard0");
    card->raise();
    QCOMPARE(card->toolTip(), cardToolTip(catalog.card(hand[0].toInt())));
    showTip(card, card->bodyRect().center().toPoint(), card->toolTip(), "hand-skill-tooltip");
    QCOMPARE(window.findChild<HandCard *>("handCard2")->toolTip(),
             cardToolTip(catalog.card(hand[2].toInt())));

    QVERIFY(window.loadFromPath(QFINDTESTDATA("fixtures/map-touching-boundary.json")));
    QTest::qWait(220);
    auto *view = window.findChild<BoardView *>("boardView");
    Placement map;
    for (const auto &p : window.session().board().placements())
        if (window.session().board().cardInfo(p).effect == CardEffect::Map) {
            map = p;
            break;
        }
    QVERIFY(map.instanceId >= 0);
    const auto point = placementPoint(window, map);
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, point);
    showTip(view->viewport(), point, cardToolTip(window.session().board().cardInfo(map)),
            "board-skill-tooltip");
    window.beginGame({"A", "B"}, 5, 42, GameMode::Lovers);
    QVERIFY(!window.findChild<HandCard *>("handCard0")->isVisible());
    QVERIFY(!QToolTip::isVisible());
}

void UiTests::cardBodyGeometry() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    window.beginGame({"A"}, 5, 42);
    QTest::qWait(40);
    auto *view = window.findChild<BoardView *>("boardView");
    const int id = window.session().currentPlayer().hand.first();
    for (int rotation = 0; rotation < 4; ++rotation) {
        const Placement placement{id, {}, rotation, 6};
        const auto bounds = view->placementRect(placement, &window);
        const auto body = view->cardBodyRect(placement, &window);
        QCOMPARE(body.center(), bounds.center());
        QCOMPARE(body.size(), rotation % 2 ? QSizeF(bounds.height(), bounds.width()) : bounds.size());
        QVERIFY(body.width() > body.height());
        view->selectCard(id, rotation);
        QCOMPARE(view->previewBodyRect(&window), body);
    }
}

void UiTests::dragCommitsLegalDrop() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    window.beginGame({"A"}, 5, 42);
    QTest::qWait(40);
    auto *card = window.findChild<HandCard *>("handCard0");
    const auto moves =
        window.session().board().legalPlacements(window.session().currentPlayer().hand.first());
    const auto found =
        std::find_if(moves.cbegin(), moves.cend(), [](const Placement &move) { return move.rotation == 0; });
    QVERIFY(found != moves.cend());
    auto *view = window.findChild<BoardView *>("boardView");
    auto *motion = window.findChild<CardMotion *>("cardMotion");
    auto dragTo = [&](QPoint point) {
        QTest::mousePress(card, Qt::LeftButton, Qt::NoModifier, card->rect().center());
        const auto global = view->viewport()->mapToGlobal(point);
        QMouseEvent move(QEvent::MouseMove, QPointF(card->mapFromGlobal(global)), QPointF(global),
                         Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(card, &move);
        QVERIFY(motion->dragging());
        QCOMPARE(QWidget::mouseGrabber(), card);
        QTest::mouseRelease(card, Qt::LeftButton, Qt::NoModifier, card->mapFromGlobal(global));
        QVERIFY(!motion->dragging());
    };
    const auto before = window.session().toJson();
    const auto blocked = view->mapFromScene(QPointF(3 * BoardView::CellPixels, 1.5 * BoardView::CellPixels));
    dragTo(blocked);
    QCOMPARE(window.session().toJson(), before);
    QCOMPARE(window.session().board().placements().size(), 1);
    window.setReducedMotion(false);
    dragTo(placementPoint(window, *found));
    QCOMPARE(window.findChild<HandCard *>("handCard0"), card);
    QCOMPARE(window.session().board().placements().size(), 2);
    QCOMPARE(window.session().board().placements().last().origin, found->origin);
    QVERIFY(window.animationBusy());
    const auto after = window.session().toJson();
    QTest::mouseRelease(card, Qt::LeftButton);
    QCOMPARE(window.session().toJson(), after);
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 1500);
}

void UiTests::zoomAndKeyboard() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    window.beginGame({"A"}, 5, 42);
    QTest::qWait(40);
    auto *view = window.findChild<BoardView *>("boardView");
    const qreal before = view->transform().m11();
    QWheelEvent wheel(QPointF(200, 180), view->viewport()->mapToGlobal(QPoint(200, 180)), {}, QPoint(0, 120),
                      Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(view->viewport(), &wheel);
    QVERIFY(view->transform().m11() > before);
    const int oldScroll = view->horizontalScrollBar()->value();
    QTest::mousePress(view->viewport(), Qt::MiddleButton, Qt::NoModifier, QPoint(210, 180));
    QTest::mouseMove(view->viewport(), QPoint(160, 180));
    QTest::mouseRelease(view->viewport(), Qt::MiddleButton, Qt::NoModifier, QPoint(160, 180));
    QVERIFY(view->horizontalScrollBar()->value() != oldScroll);
    auto *card = window.findChild<QToolButton *>("handCard0");
    QTest::mouseClick(card, Qt::LeftButton);
    view->setFocus();
    QTest::qWait(20);
    const auto iconKey = card->icon().cacheKey();
    QTest::keyClick(view, Qt::Key_R);
    QVERIFY(card->icon().cacheKey() != iconKey);
    QTest::mouseClick(card, Qt::LeftButton);
    const auto rotated = card->icon().actualSize(card->iconSize());
    QVERIFY(rotated.height() > rotated.width());
    view->setFocus();
    QTest::keyClick(view, Qt::Key_Escape);
    QVERIFY(!card->isChecked());
    QVERIFY(!window.findChild<QPushButton *>("confirmButton")->isEnabled());
}

void UiTests::sustainedPlay() {
    const int seconds = qEnvironmentVariableIntValue("BANDIDO_SOAK_SECONDS");
    if (seconds <= 0)
        QSKIP("Run separately with BANDIDO_SOAK_SECONDS=180");
    MainWindow window(false);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QTemporaryDir directory;
    const auto path = directory.filePath(QStringLiteral("持续运行.json"));
    QElapsedTimer timer;
    timer.start();
    int games = 0, actions = 0, drags = 0, saves = 0, reportedMinutes = 0, lastStage = -1, modes = 0;
    while (timer.elapsed() < seconds * 1000LL) {
        const int stage = qMin(3, int(timer.elapsed() * 4 / (seconds * 1000LL)));
        if (stage != lastStage || !window.session().started() ||
            window.session().outcome() != Outcome::Playing) {
            QStringList names;
            for (int index = 0; index < 1 + stage; ++index)
                names.append(QString("玩家%1").arg(index + 1));
            window.beginGame(names, stage % 2 ? 5 : 6, 1000 + games, static_cast<GameMode>(stage));
            lastStage = stage;
            modes |= 1 << stage;
            ++games;
            QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 4500);
        }
        auto *reveal = window.findChild<QPushButton *>("revealHandButton");
        if (reveal->isVisible()) {
            QTest::mouseClick(reveal, Qt::LeftButton);
            QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 2000);
        }
        if (window.session().phase() == TurnPhase::MapRemoval) {
            const auto group = test::removalGroup(window.session());
            QVERIFY(!group.isEmpty());
            auto *view = window.findChild<BoardView *>("boardView");
            view->fitBoard();
            QTest::qWait(220);
            for (int id : group)
                for (const auto &p : window.session().board().placements())
                    if (p.instanceId == id)
                        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                                          placementPoint(window, p));
            auto *remove = window.findChild<QPushButton *>("mapRemoveButton");
            QVERIFY(remove->isEnabled());
            QTest::mouseClick(remove, Qt::LeftButton);
        } else if (window.session().phase() == TurnPhase::AlarmDiscard) {
            const int discarded = window.session().discarded().size();
            QTest::mouseClick(window.findChild<HandCard *>("handCard0"), Qt::LeftButton);
            QCOMPARE(window.session().discarded().size(), discarded + 1);
        } else if (!window.session().handHasMove()) {
            QTest::mouseClick(window.findChild<QPushButton *>("exchangeButton"), Qt::LeftButton);
        } else {
            bool played = false;
            for (int index = 0; index < window.session().currentPlayer().hand.size() && !played; ++index) {
                if (window.session().phase() == TurnPhase::AlarmPlacement &&
                    window.session().currentPlayer().hand[index] != window.session().forcedCard())
                    continue;
                const auto moves =
                    window.session().board().legalPlacements(window.session().currentPlayer().hand.at(index));
                if (moves.isEmpty())
                    continue;
                const auto move = moves.at(actions % moves.size());
                QTest::mouseClick(window.findChild<QToolButton *>(QString("handCard%1").arg(index)),
                                  Qt::LeftButton);
                for (int turn = 0; turn < move.rotation; ++turn)
                    QTest::mouseClick(window.findChild<QPushButton *>("rotateButton"), Qt::LeftButton);
                auto *view = window.findChild<BoardView *>("boardView");
                view->centerOn(QPointF(move.origin.x * 24, move.origin.y * 24));
                const auto point = placementPoint(window, move);
                const int oldSize = window.session().board().placements().size();
                if (actions % 2 == 0) {
                    auto *card = window.findChild<HandCard *>(QString("handCard%1").arg(index));
                    QTest::mousePress(card, Qt::LeftButton, Qt::NoModifier, card->rect().center());
                    const auto global = view->viewport()->mapToGlobal(point);
                    QMouseEvent event(QEvent::MouseMove, QPointF(card->mapFromGlobal(global)),
                                      QPointF(global), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(card, &event);
                    QVERIFY(window.findChild<CardMotion *>("cardMotion")->dragging());
                    QTest::qWait(80);
                    QTest::mouseRelease(card, Qt::LeftButton, Qt::NoModifier, card->mapFromGlobal(global));
                    ++drags;
                } else {
                    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, point);
                    auto *confirm = window.findChild<QPushButton *>("confirmButton");
                    QVERIFY(confirm->isEnabled());
                    QTest::mouseClick(confirm, Qt::LeftButton);
                }
                if (window.session().board().placements().size() != oldSize + 1) {
                    window.saveToPath(QCoreApplication::applicationDirPath() + "/soak-failure.json");
                    qWarning() << "Uncommitted move" << actions << window.session().turn() << index
                               << move.origin.x << move.origin.y << move.rotation
                               << window.findChild<QLabel *>("instructionLabel")->text();
                }
                QCOMPARE(window.session().board().placements().size(), oldSize + 1);
                QCOMPARE(window.session().board().placements().last().origin, move.origin);
                QCOMPARE(window.session().board().placements().last().rotation, move.rotation);
                played = true;
            }
            QVERIFY(played);
        }
        ++actions;
        QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 4500);
        if (actions % 20 == 0) {
            const auto before = window.session().toJson();
            QVERIFY(window.saveToPath(path));
            QVERIFY(window.loadFromPath(path));
            QCOMPARE(window.session().toJson(), before);
            QTest::qWait(220);
            ++saves;
        }
        QTest::qWait(100);
        if (timer.elapsed() / 60000 > reportedMinutes) {
            ++reportedMinutes;
            qInfo("Soak progress: %d minutes, %d games, %d actions, %d drags, %d save/load cycles",
                  reportedMinutes, games, actions, drags, saves);
        }
    }
    qInfo("Soak: %lld ms, %d games, %d actions, %d drags, %d save/load cycles", timer.elapsed(), games,
          actions, drags, saves);
    QVERIFY(actions > 0);
    QVERIFY(saves > 0);
    QCOMPARE(modes, 15);
}

void UiTests::introNavigationAndCancel() {
    MainWindow window(false);
    window.show();
    QTest::qWait(30);
    capture(&window, "menu");
    QTest::mouseClick(window.findChild<QPushButton *>("startGameButton"), Qt::LeftButton);
    auto *intro = window.findChild<QDialog *>("rulesDialog");
    QVERIFY(intro);
    QTest::qWait(30);
    capture(intro, "intro");
    QVERIFY(!window.session().started());
    auto *next = intro->findChild<QPushButton *>("lessonNext");
    auto *previous = intro->findChild<QPushButton *>("lessonPrevious");
    QVERIFY(!previous->isEnabled());
    QTest::mouseClick(next, Qt::LeftButton);
    QVERIFY(intro->findChild<QLabel *>("lessonTitle")->text().contains(QStringLiteral("接起来")));
    QTest::mouseClick(previous, Qt::LeftButton);
    QVERIFY(!previous->isEnabled());
    QTest::mouseClick(intro->findChild<QPushButton *>("lessonCancel"), Qt::LeftButton);
    QVERIFY(!window.session().started());
    QTest::qWait(20);
    QTest::mouseClick(window.findChild<QPushButton *>("startGameButton"), Qt::LeftButton);
    intro = window.findChild<QDialog *>("rulesDialog");
    QVERIFY(intro);
    for (int page = 0; page < 3; ++page)
        QTest::mouseClick(intro->findChild<QPushButton *>("lessonNext"), Qt::LeftButton);
    QTest::qWait(20);
    capture(intro, "intro-victory");
    QTest::mouseClick(intro->findChild<QPushButton *>("lessonNext"), Qt::LeftButton);
    QVERIFY(window.session().started());
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 4500);
}

void UiTests::animatedOpeningAndRefill() {
    MainWindow window(false);
    window.show();
    QTest::qWait(30);
    QTimer recording;
    QVector<QPixmap> frames;
    connect(&recording, &QTimer::timeout, &window, [&] {
        frames.append(window.grab().scaled(792, 540, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    });
    if (!qEnvironmentVariableIsEmpty("BANDIDO_REVIEW_DIR"))
        recording.start(60);
    QSignalSpy complete(&window, &MainWindow::presentationFinished);
    window.beginGame({"A"}, 5, 42);
    QVERIFY(window.animationBusy());
    QVERIFY(!window.findChild<QToolButton *>("handCard0")->isEnabled());
    QTest::qWait(260);
    capture(&window, "shuffle");
    QTest::qWait(600);
    capture(&window, "deal");
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 2500);
    QVERIFY(complete.count() >= 1);
    capture(&window, "table");
    const auto move =
        window.session().board().legalPlacements(window.session().currentPlayer().hand.first()).first();
    QTest::mouseClick(window.findChild<QToolButton *>("handCard0"), Qt::LeftButton);
    for (int turn = 0; turn < move.rotation; ++turn)
        QTest::mouseClick(window.findChild<QPushButton *>("rotateButton"), Qt::LeftButton);
    auto *view = window.findChild<BoardView *>("boardView");
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, placementPoint(window, move));
    QTest::mouseClick(window.findChild<QPushButton *>("confirmButton"), Qt::LeftButton);
    QVERIFY(window.animationBusy());
    QCOMPARE(window.session().board().placements().size(), 2);
    QTest::keyClick(view, Qt::Key_Return);
    QTest::mouseClick(window.findChild<QPushButton *>("confirmButton"), Qt::LeftButton);
    QCOMPARE(window.session().board().placements().size(), 2);
    QTest::qWait(180);
    capture(&window, "place");
    QTest::qWait(180);
    capture(&window, "refill");
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 2000);
    QCOMPARE(window.session().deckSize(), 65);
    QCOMPARE(window.session().currentPlayer().hand.size(), 3);
    capture(&window, "after-play");
    recording.stop();
    const auto directory = qEnvironmentVariable("BANDIDO_REVIEW_DIR");
    for (int index = 0; index < frames.size(); ++index)
        frames.at(index).save(directory + QString("/motion-%1.png").arg(index, 3, 10, QChar('0')));
}

void UiTests::animationInterruption() {
    MainWindow window(false);
    window.show();
    QTest::qWait(30);
    window.beginGame({"A"}, 5, 42);
    QTemporaryDir directory;
    const auto path = directory.filePath("during-animation.json");
    QVERIFY(window.saveToPath(path));
    QVERIFY(window.loadFromPath(path));
    QVERIFY(!window.animationBusy());
    QTest::qWait(1350);
    QVERIFY(!window.animationBusy());
    QCOMPARE(window.session().seed(), quint32(42));
    window.beginGame({"B"}, 6, 74);
    QTest::qWait(100);
    QVERIFY(window.animationBusy());
    window.findChild<QAction *>("homeAction")->trigger();
    QVERIFY(window.findChild<SceneSlide *>("sceneSlide")->busy());
    QTest::qWait(1350);
    QVERIFY(!window.findChild<CardMotion *>("cardMotion")->isVisible());
    window.beginGame({"C"}, 5, 75);
    window.close();
    QVERIFY(!window.animationBusy());
    QTest::qWait(100);
}

void UiTests::multiplayerAnimationPrivacy() {
    MainWindow window(false);
    window.show();
    QTest::qWait(30);
    window.beginGame({"A", "B", "C", "D"}, 6, 43);
    QTest::qWait(700);
    capture(&window, "multiplayer-deal");
    QVERIFY(!window.findChild<HandCard *>("handCard0")->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 4500);
    auto *reveal = window.findChild<QPushButton *>("revealHandButton");
    QVERIFY(reveal->isVisible());
    QTest::mouseClick(reveal, Qt::LeftButton);
    QVERIFY(window.animationBusy());
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 2500);
    QVERIFY(window.findChild<HandCard *>("handCard0")->isVisible());
    const auto move =
        window.session().board().legalPlacements(window.session().currentPlayer().hand.first()).first();
    QTest::mouseClick(window.findChild<QToolButton *>("handCard0"), Qt::LeftButton);
    for (int turn = 0; turn < move.rotation; ++turn)
        QTest::mouseClick(window.findChild<QPushButton *>("rotateButton"), Qt::LeftButton);
    auto *view = window.findChild<BoardView *>("boardView");
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, placementPoint(window, move));
    QTest::mouseClick(window.findChild<QPushButton *>("confirmButton"), Qt::LeftButton);
    QVERIFY(!window.findChild<HandCard *>("handCard0")->isVisible());
    QCOMPARE(window.session().currentPlayerIndex(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 2000);
    QVERIFY(reveal->isVisible());
    capture(&window, "handoff");
}

void UiTests::reducedMotionAndWindowResize() {
    MainWindow window(false);
    window.show();
    QTest::qWait(30);
    window.findChild<QSpinBox *>("playerCount")->setValue(4);
    window.findChild<QCheckBox *>("seedOption")->setChecked(true);
    window.resize(1060, 760);
    QTest::qWait(30);
    capture(&window, "menu-small-4");
    QCOMPARE(window.size(), QSize(1060, 760));
    auto *start = window.findChild<QPushButton *>("startGameButton");
    auto *lastName = window.findChild<QLineEdit *>("playerName3");
    QVERIFY(!lastName->isVisible());
    QVERIFY(window.rect().contains(start->mapTo(&window, start->rect().bottomRight())));
    QTest::mouseClick(window.findChild<QPushButton *>("menuSettingsButton"), Qt::LeftButton);
    QTest::qWait(30);
    QVERIFY(lastName->isVisible());
    capture(window.findChild<QDialog *>("settingsDialog"), "settings");
    QTest::mouseClick(window.findChild<QPushButton *>("settingsDone"), Qt::LeftButton);
    window.beginGame({"A"}, 5, 42);
    window.setReducedMotion(true);
    QVERIFY(!window.animationBusy());
    QTest::qWait(50);
    QVERIFY(!window.animationBusy());
    window.resize(1320, 900);
    window.setReducedMotion(false);
    window.beginGame({"A"}, 5, 42);
    QTest::qWait(100);
    window.resize(1060, 760);
    QTest::qWait(50);
    QVERIFY(!window.animationBusy());
    QVERIFY(window.findChild<HandCard *>("handCard0")->isEnabled());
    capture(&window, "small-window");
}

void UiTests::graphicalMenuAndDragEasing() {
    MainWindow window(false);
    window.show();
    QTest::qWait(30);
    QTest::mouseClick(window.findChild<QPushButton *>("playersChoice3"), Qt::LeftButton);
    QCOMPARE(window.findChild<QSpinBox *>("playerCount")->value(), 3);
    QVERIFY(!window.findChild<QSpinBox *>("playerCount")->isVisible());
    QTest::mouseClick(window.findChild<QPushButton *>("difficultyChoice6"), Qt::LeftButton);
    QVERIFY(window.findChild<QPushButton *>("difficultyChoice6")->isChecked());
    window.setReducedMotion(true);
    window.beginGame({"A"}, 5, 42);
    QTest::qWait(40);
    window.setReducedMotion(false);
    auto *card = window.findChild<HandCard *>("handCard0");
    auto *view = window.findChild<BoardView *>("boardView");
    auto *motion = window.findChild<CardMotion *>("cardMotion");
    auto moveMouse = [&](QPoint global) {
        QMouseEvent event(QEvent::MouseMove, QPointF(card->mapFromGlobal(global)), QPointF(global),
                          Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(card, &event);
    };
    auto startDrag = [&] {
        QTest::mousePress(card, Qt::LeftButton, Qt::NoModifier, card->rect().center());
        moveMouse(card->mapToGlobal(card->rect().center() + QPoint(25, -15)));
        QVERIFY(motion->dragging());
    };
    startDrag();
    const auto initial = motion->dragRect();
    const auto blocked = view->viewport()->mapToGlobal(view->mapFromScene(QPointF(72, 36)));
    moveMouse(blocked);
    QCOMPARE(motion->dragRect(), initial);
    QTRY_VERIFY_WITH_TIMEOUT(motion->dragRect() != initial, 500);
    QTest::qWait(220);
    const qreal beforeAngle = motion->dragAngle();
    QTest::keyClick(view, Qt::Key_E);
    QCOMPARE(motion->dragAngle(), beforeAngle);
    QTest::qWait(50);
    QVERIFY(motion->dragAngle() > beforeAngle && motion->dragAngle() < 90);
    QTest::qWait(180);
    QVERIFY(qAbs(motion->dragAngle() - 90) < 0.01);
    capture(&window, "drag-rotated");
    QTest::mouseRelease(card, Qt::LeftButton, Qt::NoModifier, card->mapFromGlobal(blocked));
    QVERIFY(!motion->dragging());
    QVERIFY(window.animationBusy());
    QCOMPARE(window.session().board().placements().size(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 1000);
    QVERIFY(card->isEnabled());
    startDrag();
    QTest::keyClick(view, Qt::Key_Escape);
    QVERIFY(!motion->dragging());
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 1000);
    QCOMPARE(window.session().board().placements().size(), 1);
    startDrag();
    window.resize(1060, 760);
    QTest::qWait(30);
    QVERIFY(!motion->dragging());
    QVERIFY(!window.animationBusy());
    QTest::mouseRelease(card, Qt::LeftButton);
    QVERIFY(card->isEnabled());
    const auto moves =
        window.session().board().legalPlacements(window.session().currentPlayer().hand.first());
    const auto found =
        std::find_if(moves.cbegin(), moves.cend(), [](const Placement &move) { return move.rotation == 0; });
    QVERIFY(found != moves.cend());
    QTest::mouseClick(card, Qt::LeftButton);
    QTest::qWait(220);
    startDrag();
    const auto target = view->viewport()->mapToGlobal(placementPoint(window, *found));
    moveMouse(target);
    QTest::qWait(140);
    const auto beforeRelease = motion->dragRect();
    QVERIFY(window.findChild<QLabel *>("instructionLabel")->text().isEmpty());
    capture(&window, "drag-legal");
    QTest::mouseRelease(card, Qt::LeftButton, Qt::NoModifier, card->mapFromGlobal(target));
    QCOMPARE(window.session().board().placements().size(), 2);
    QVERIFY(window.animationBusy());
    QVERIFY(!motion->dragging());
    QCOMPARE(motion->dragRect(), beforeRelease);
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 1500);
    QCOMPARE(window.session().deckSize(), 65);
    const auto scale = view->transform().m11();
    QWheelEvent wheel(QPointF(200, 180), view->viewport()->mapToGlobal(QPoint(200, 180)), {}, QPoint(0, 120),
                      Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(view->viewport(), &wheel);
    QCOMPARE(view->transform().m11(), scale);
    QTest::qWait(50);
    QVERIFY(view->transform().m11() > scale && view->transform().m11() < scale * 1.13);
    QTest::qWait(180);
    QVERIFY(qAbs(view->transform().m11() - scale * 1.13) < 0.001);
}

void UiTests::rotatedDragDrop() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    window.beginGame({"A"}, 5, 42);
    QTest::qWait(30);
    auto *card = window.findChild<HandCard *>("handCard0");
    auto *view = window.findChild<BoardView *>("boardView");
    auto *motion = window.findChild<CardMotion *>("cardMotion");
    const auto moves =
        window.session().board().legalPlacements(window.session().currentPlayer().hand.first());
    const auto move =
        std::find_if(moves.cbegin(), moves.cend(), [](const Placement &p) { return p.rotation == 1; });
    QVERIFY(move != moves.cend());
    window.setReducedMotion(false);
    QTest::mouseClick(card, Qt::LeftButton);
    QTest::mousePress(card, Qt::LeftButton, Qt::NoModifier, card->rect().center());
    const auto global = view->viewport()->mapToGlobal(placementPoint(window, *move));
    QMouseEvent event(QEvent::MouseMove, QPointF(card->mapFromGlobal(global)), QPointF(global), Qt::NoButton,
                      Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(card, &event);
    QVERIFY(motion->dragging());
    QCOMPARE(QWidget::mouseGrabber(), card);
    QTRY_VERIFY_WITH_TIMEOUT(qAbs(motion->dragAngle()) < 0.01, 700);
    QSignalSpy rotations(card, &HandCard::dragRotateRequested);
    const QPoint local = card->mapFromGlobal(global);
    QMouseEvent rightPress(QEvent::MouseButtonPress, QPointF(local), QPointF(global), Qt::RightButton,
                           Qt::LeftButton | Qt::RightButton, Qt::NoModifier);
    QApplication::sendEvent(QWidget::mouseGrabber(), &rightPress);
    QMouseEvent rightRelease(QEvent::MouseButtonRelease, QPointF(local), QPointF(global), Qt::RightButton,
                             Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(QWidget::mouseGrabber(), &rightRelease);
    QCOMPARE(rotations.count(), 1);
    QCOMPARE(QWidget::mouseGrabber(), card);
    QVERIFY(motion->dragging());
    QCOMPARE(window.session().board().placements().size(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(qAbs(motion->dragAngle() - 90) < 0.01, 700);
    QTest::mouseRelease(card, Qt::LeftButton, Qt::NoModifier, card->mapFromGlobal(global));
    QCOMPARE(window.session().board().placements().size(), 2);
    QCOMPARE(window.session().board().placements().last().rotation, 1);
    QCOMPARE(window.session().board().placements().last().origin, move->origin);
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 1500);
    QVERIFY(card->isEnabled());
}

void UiTests::bandidaModesPlayable() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    QTest::qWait(30);
    QTest::mouseClick(window.findChild<QPushButton *>("escapeModeButton"), Qt::LeftButton);
    QTest::mouseClick(window.findChild<QPushButton *>("startGameButton"), Qt::LeftButton);
    QVERIFY(!window.session().started());
    auto *rules = window.findChild<QDialog *>("bandidaRulesDialog");
    QVERIFY(rules && rules->isVisible());
    capture(rules, "bandida-rules");
    QTest::mouseClick(rules->findChild<QPushButton *>("bandidaRulesDone"), Qt::LeftButton);
    QCOMPARE(window.session().mode(), GameMode::Escape);
    for (int m = 1; m <= 3; ++m) {
        window.beginGame({"A"}, 5, 42, static_cast<GameMode>(m));
        QCOMPARE(window.session().deckSize() + 3, 68 + m);
        const auto hand = window.session().currentPlayer().hand;
        int index = 0;
        while (index < hand.size() && window.session().board().legalPlacements(hand[index]).isEmpty())
            ++index;
        QVERIFY(index < hand.size());
        const auto move = window.session().board().legalPlacements(hand[index]).first();
        QTest::mouseClick(window.findChild<QToolButton *>(QString("handCard%1").arg(index)), Qt::LeftButton);
        for (int i = 0; i < move.rotation; ++i)
            QTest::mouseClick(window.findChild<QPushButton *>("rotateButton"), Qt::LeftButton);
        auto *view = window.findChild<BoardView *>("boardView");
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, placementPoint(window, move));
        QVERIFY(window.findChild<QPushButton *>("confirmButton")->isEnabled());
        QTest::mouseClick(window.findChild<QPushButton *>("confirmButton"), Qt::LeftButton);
        QCOMPARE(window.session().board().placements().size(), 2);
        capture(&window, QString("bandida-mode-%1").arg(m));
        QTemporaryDir directory;
        const auto path = directory.filePath("bandida.json");
        QVERIFY(window.saveToPath(path));
        const auto before = window.session().toJson();
        QVERIFY(window.loadFromPath(path));
        QCOMPARE(window.session().toJson(), before);
    }
}

void UiTests::dragAfterAnimatedLoad() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    window.beginGame({"A"}, 5, 42);
    QTest::qWait(30);
    auto *card = window.findChild<HandCard *>("handCard0");
    auto *view = window.findChild<BoardView *>("boardView");
    auto first =
        window.session().board().legalPlacements(window.session().currentPlayer().hand.first()).first();
    QTest::mouseClick(card, Qt::LeftButton);
    for (int turn = 0; turn < first.rotation; ++turn)
        QTest::mouseClick(window.findChild<QPushButton *>("rotateButton"), Qt::LeftButton);
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, placementPoint(window, first));
    QTest::mouseClick(window.findChild<QPushButton *>("confirmButton"), Qt::LeftButton);
    QTemporaryDir directory;
    const auto path = directory.filePath("camera.json");
    QVERIFY(window.saveToPath(path));
    view->scale(1.5, 1.5);
    view->centerOn(QPointF(180, 60));
    window.setReducedMotion(false);
    QVERIFY(window.loadFromPath(path));
    QTest::mouseClick(card, Qt::LeftButton);
    const auto moves =
        window.session().board().legalPlacements(window.session().currentPlayer().hand.first());
    const auto move =
        std::find_if(moves.cbegin(), moves.cend(), [](const Placement &p) { return p.rotation == 0; });
    QVERIFY(move != moves.cend());
    const auto shape = window.session().board().shape(*move);
    view->centerOn(
        QPointF((move->origin.x + shape.width / 2.0) * 24, (move->origin.y + shape.height / 2.0) * 24));
    const auto global = view->viewport()->mapToGlobal(placementPoint(window, *move));
    QTest::mousePress(card, Qt::LeftButton, Qt::NoModifier, card->rect().center());
    QMouseEvent event(QEvent::MouseMove, QPointF(card->mapFromGlobal(global)), QPointF(global), Qt::NoButton,
                      Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(card, &event);
    QVERIFY(window.findChild<CardMotion *>("cardMotion")->dragging());
    const auto scale = view->transform().m11();
    const auto center = view->mapToScene(view->viewport()->rect().center());
    QTest::qWait(220);
    QCOMPARE(view->transform().m11(), scale);
    QCOMPARE(view->mapToScene(view->viewport()->rect().center()), center);
    QTest::mouseRelease(card, Qt::LeftButton, Qt::NoModifier, card->mapFromGlobal(global));
    QCOMPARE(window.session().board().placements().size(), 3);
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 1500);
}

void UiTests::fanHandAndAutomaticExchange() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.raise();
    window.activateWindow();
    window.beginGame({"A"}, 5, 42);
    QTest::qWait(40);
    QVERIFY(!window.windowIcon().isNull());
    QVERIFY(gameFontFamily().contains("KuaiLe"));
    auto *a = window.findChild<HandCard *>("handCard0"), *b = window.findChild<HandCard *>("handCard1"),
         *c = window.findChild<HandCard *>("handCard2");
    QVERIFY(a->angle() < b->angle() && b->angle() < c->angle());
    QVERIFY(a->faceRect().height() > a->faceRect().width());
    QVERIFY(a->geometry().intersects(b->geometry()));
    QVERIFY(b->x() - a->x() >= 125);
    capture(&window, "fan-hand");
    QVERIFY(a->mask().contains(a->rect().center()));
    QCOMPARE(window.childAt(window.mapFromGlobal(a->mapToGlobal(a->rect().center()))), a);
    capture(&window, "fan-hand");
    const auto catalog = Catalog::loadDefault();
    const auto blocked = test::blockedSession(catalog);
    QTemporaryDir directory;
    const auto path = directory.filePath("blocked.json");
    QVERIFY(SaveRepository::save(path, blocked));
    window.setReducedMotion(false);
    QVERIFY(window.loadFromPath(path));
    const int turn = window.session().turn();
    QVERIFY(window.findChild<QPushButton *>("exchangeButton")->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(window.session().turn() > turn, 2000);
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 2500);
    QVERIFY(window.session().handHasMove());
    capture(&window, "auto-exchanged");
}

void UiTests::bandidaForcedActions() {
    const auto catalog = Catalog::loadDefault();
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    QTemporaryDir directory;
    const auto path = directory.filePath("pending.json");
    for (const auto phase : {TurnPhase::MapRemoval, TurnPhase::AlarmPlacement, TurnPhase::AlarmDiscard}) {
        const auto pending = test::bandidaPending(catalog, phase);
        QVERIFY(SaveRepository::save(path, pending));
        QVERIFY(window.loadFromPath(path));
        QCOMPARE(window.session().phase(), phase);
        auto *view = window.findChild<BoardView *>("boardView");
        if (phase == TurnPhase::MapRemoval) {
            const auto group = test::removalGroup(window.session());
            for (int id : group)
                for (const auto &p : window.session().board().placements())
                    if (p.instanceId == id)
                        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                                          placementPoint(window, p));
            auto *remove = window.findChild<QPushButton *>("mapRemoveButton");
            QVERIFY(remove->isEnabled());
            capture(&window, "map-choice");
            const int count = window.session().discarded().size();
            QTest::mouseClick(remove, Qt::LeftButton);
            QVERIFY(window.session().discarded().size() > count);
        } else if (phase == TurnPhase::AlarmPlacement) {
            const int index = window.session().currentPlayer().hand.indexOf(window.session().forcedCard());
            const auto move = window.session().board().legalPlacements(window.session().forcedCard()).first();
            QTest::mouseClick(window.findChild<HandCard *>(QString("handCard%1").arg(index)), Qt::LeftButton);
            for (int i = 0; i < move.rotation; ++i)
                QTest::mouseClick(window.findChild<QPushButton *>("rotateButton"), Qt::LeftButton);
            QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, placementPoint(window, move));
            QVERIFY(window.findChild<QPushButton *>("confirmButton")->isEnabled());
            capture(&window, "alarm-place");
            QTest::mouseClick(window.findChild<QPushButton *>("confirmButton"), Qt::LeftButton);
            QVERIFY(window.session().phase() != TurnPhase::AlarmPlacement);
        } else {
            const int count = window.session().discarded().size();
            capture(&window, "alarm-discard");
            QTest::mouseClick(window.findChild<HandCard *>("handCard0"), Qt::LeftButton);
            QCOMPARE(window.session().discarded().size(), count + 1);
        }
        QVERIFY(window.saveToPath(path));
        const auto before = window.session().toJson();
        QVERIFY(window.loadFromPath(path));
        QCOMPARE(window.session().toJson(), before);
    }
}

void UiTests::mapAfterBrokenTool_data() {
    QTest::addColumn<QSize>("size");
    QTest::addColumn<bool>("emptyHand");
    QTest::addColumn<bool>("reducedMotion");
    for (const auto size : {QSize(1060, 760), QSize(1280, 900)})
        for (bool empty : {false, true})
            for (bool reduced : {false, true})
                QTest::newRow(qPrintable(QString("%1x%2-empty%3-reduced%4")
                                             .arg(size.width())
                                             .arg(size.height())
                                             .arg(empty)
                                             .arg(reduced)))
                    << size << empty << reduced;
}

void UiTests::mapAfterBrokenTool() {
    QFETCH(QSize, size);
    QFETCH(bool, emptyHand);
    QFETCH(bool, reducedMotion);
    const auto catalog = Catalog::loadDefault();
    Session pending(catalog);
    QVERIFY(SaveRepository::load(QFINDTESTDATA("fixtures/broken-tool-map.json"), &pending));
    QVERIFY(pending.currentPlayer().brokenTool);
    QVERIFY(!pending.currentPlayer().hand.isEmpty());
    QCOMPARE(pending.mapCount(), 3);
    if (emptyHand) {
        auto state = pending.toJson(false);
        auto players = state["players"].toArray();
        auto player = players[0].toObject();
        auto deck = player["hand"].toArray();
        for (const auto &id : state["deck"].toArray())
            deck.append(id);
        player["hand"] = QJsonArray{};
        players[0] = player;
        state["players"] = players;
        state["deck"] = deck;
        state["history"] = QJsonArray{QJsonObject{{"label", "Map after last hand card"}, {"state", state}}};
        QVERIFY(pending.restore(state));
    }
    MainWindow window(false);
    window.setReducedMotion(reducedMotion);
    window.resize(size);
    window.show();
    QTemporaryDir directory;
    const auto path = directory.filePath("broken-tool-map.json");
    QVERIFY(SaveRepository::save(path, pending));
    QVERIFY(window.loadFromPath(path));
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 2000);
    QTest::qWait(220);
    auto *view = window.findChild<BoardView *>("boardView");
    const auto group = test::removalGroup(window.session());
    QCOMPARE(group.size(), 3);
    for (int id : group)
        for (const auto &placement : window.session().board().placements())
            if (placement.instanceId == id)
                QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                                  placementPoint(window, placement));
    auto *remove = window.findChild<QPushButton *>("mapRemoveButton");
    QVERIFY(remove->isVisible());
    QVERIFY(remove->isEnabled());
    QCOMPARE(remove->text(), QStringLiteral("移除 3 张牌"));
    capture(&window, QString("map-selected-%1").arg(QTest::currentDataTag()));
    const QRect buttonRect(remove->mapTo(&window, QPoint()), remove->size());
    for (const auto *pile : window.findChildren<DeckWidget *>()) {
        const QRect pileRect(pile->mapTo(&window, QPoint()), pile->size());
        QVERIFY2(!buttonRect.intersects(pileRect), "Map confirmation is covered by a card pile");
    }
    const auto point = remove->mapTo(&window, remove->rect().center());
    auto *target = window.childAt(point);
    QCOMPARE(target, remove);
    QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, target->mapFrom(&window, point));
    QCOMPARE(window.session().discarded().size(), pending.discarded().size() + 3);
    if (emptyHand) {
        QCOMPARE(window.session().currentPlayer().hand.size(), 3);
        QCOMPARE(window.session().deckSize(), pending.deckSize() - 3);
    } else {
        QCOMPARE(window.session().currentPlayer().hand, pending.currentPlayer().hand);
        QCOMPARE(window.session().deckSize(), pending.deckSize());
    }
    QCOMPARE(window.session().currentPlayer().brokenTool, !emptyHand);
    QCOMPARE(window.session().phase(), TurnPhase::Ready);
    int partners = 0;
    for (const auto &id : window.session().toJson(false)["deck"].toArray())
        partners += catalog.card(id.toInt()).effect == CardEffect::Partner;
    QCOMPARE(partners, 1);
    for (const auto &placement : window.session().board().placements())
        QVERIFY(!group.contains(placement.instanceId));
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 3000);
    capture(&window, QString("map-removed-%1").arg(QTest::currentDataTag()));
}

void UiTests::mapDisconnectedBoundary() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    QVERIFY(window.loadFromPath(QFINDTESTDATA("fixtures/map-touching-boundary.json")));
    auto *view = window.findChild<BoardView *>("boardView");
    const auto before = window.session().toJson();
    auto pick = [&](int id) {
        for (const auto &p : window.session().board().placements())
            if (p.instanceId == id) {
                QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                                  placementPoint(window, p));
                return;
            }
        QFAIL("Requested card is not on the board");
    };
    auto disconnected = [&] {
        QSet<int> ids;
        for (auto *item : view->scene()->items())
            if (item->data(0) == "mapDisconnected")
                ids.insert(item->data(1).toInt());
        return ids;
    };
    for (int id : {132, 136, 125})
        pick(id);
    auto *remove = window.findChild<QPushButton *>("mapRemoveButton");
    QVERIFY(remove->isEnabled());
    QTest::mouseClick(remove, Qt::LeftButton);
    QCOMPARE(window.session().toJson(), before);
    QCOMPARE(disconnected(), (QSet<int>{75, 94, 106, 108, 117, 127}));
    capture(&window, "map-disconnected-explained");
    pick(136);
    QVERIFY(disconnected().isEmpty());
    pick(106);
    window.setReducedMotion(false);
    QTest::mouseClick(remove, Qt::LeftButton);
    QCOMPARE(window.session().board().placements().size(), 20);
    QCOMPARE(window.session().discarded().size(), 7);
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 3000);
    QVERIFY(disconnected().isEmpty());
    for (const auto &p : window.session().board().placements())
        QVERIFY(p.instanceId != 132 && p.instanceId != 125 && p.instanceId != 106);
    capture(&window, "map-alternative-removed");
}

void UiTests::livingMenu() {
    MainWindow window(false);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *backdrop = window.findChild<MenuBackdrop *>();
    auto *title = window.findChild<PlayfulTitle *>();
    const auto first = title->grab().toImage();
    QTest::qWait(900);
    QVERIFY(title->grab().toImage() != first);
    capture(&window, "menu-living");
    auto *button = window.findChild<QPushButton *>("loversModeButton");
    QTest::mouseMove(&window, QPoint(1, 1));
    QTest::qWait(300);
    const auto normal = button->grab().toImage();
    QEnterEvent enter(QPointF(button->rect().center()),
                      QPointF(button->mapTo(&window, button->rect().center())),
                      QPointF(button->mapToGlobal(button->rect().center())));
    QApplication::sendEvent(button, &enter);
    QTest::qWait(200);
    QVERIFY(button->grab().toImage() != normal);
    capture(&window, "menu-hover");
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(button, &leave);
    QTest::mouseMove(&window, QPoint(1, 1));
    QTest::qWait(4400);
    capture(&window, "menu-wind");
    window.setReducedMotion(true);
    QTest::qWait(300);
    const auto stillBackground = backdrop->grab().toImage(), stillTitle = title->grab().toImage();
    QTest::qWait(400);
    QCOMPARE(backdrop->grab().toImage(), stillBackground);
    QCOMPARE(title->grab().toImage(), stillTitle);
    QTest::mouseClick(button, Qt::LeftButton);
    QTest::mouseClick(window.findChild<QPushButton *>("menuRulesButton"), Qt::LeftButton);
    auto *intro = window.findChild<QDialog *>("bandidaRulesDialog");
    QVERIFY(intro->findChild<QLabel *>("loversArrivalRule"));
    intro->reject();
}

void UiTests::discardMotion() {
    const auto catalog = Catalog::loadDefault();
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    QTemporaryDir directory;
    const auto path = directory.filePath("discard-motion.json");
    auto *pile = window.findChild<DeckWidget *>("discardPile");
    for (const auto phase : {TurnPhase::MapRemoval, TurnPhase::AlarmDiscard, TurnPhase::AlarmPlacement}) {
        window.setReducedMotion(true);
        const auto pending = test::bandidaPending(
            catalog, phase, phase == TurnPhase::AlarmPlacement ? CardEffect::AlarmDeck : CardEffect::None);
        QVERIFY(SaveRepository::save(path, pending));
        QVERIFY(window.loadFromPath(path));
        auto *view = window.findChild<BoardView *>("boardView");
        const int oldCount = window.session().discarded().size();
        QCOMPARE(pile->count(), oldCount);
        if (phase == TurnPhase::MapRemoval) {
            for (int id : test::removalGroup(window.session()))
                for (const auto &p : window.session().board().placements())
                    if (p.instanceId == id)
                        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                                          placementPoint(window, p));
            window.setReducedMotion(false);
            QTest::mouseClick(window.findChild<QPushButton *>("mapRemoveButton"), Qt::LeftButton);
        } else if (phase == TurnPhase::AlarmDiscard) {
            window.setReducedMotion(false);
            QTest::mouseClick(window.findChild<HandCard *>("handCard0"), Qt::LeftButton);
        } else {
            const int index = window.session().currentPlayer().hand.indexOf(window.session().forcedCard());
            const auto move = window.session().board().legalPlacements(window.session().forcedCard()).first();
            QTest::mouseClick(window.findChild<HandCard *>(QString("handCard%1").arg(index)), Qt::LeftButton);
            for (int i = 0; i < move.rotation; ++i)
                QTest::mouseClick(window.findChild<QPushButton *>("rotateButton"), Qt::LeftButton);
            QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, placementPoint(window, move));
            window.setReducedMotion(false);
            QTest::mouseClick(window.findChild<QPushButton *>("confirmButton"), Qt::LeftButton);
        }
        QVERIFY(window.animationBusy());
        QCOMPARE(pile->count(), oldCount);
        QVERIFY(window.session().discarded().size() > oldCount);
        QTest::qWait(460);
        capture(&window, QString("discard-flight-%1").arg(static_cast<int>(phase)));
        QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 2500);
        QCOMPARE(pile->count(), window.session().discarded().size());
        const auto state = window.session().toJson();
        QVERIFY(window.saveToPath(path));
        window.setReducedMotion(true);
        QVERIFY(window.loadFromPath(path));
        QCOMPARE(window.session().toJson(), state);
        QCOMPARE(pile->count(), window.session().discarded().size());
    }
    const auto blocked = test::blockedSession(catalog);
    QVERIFY(SaveRepository::save(path, blocked));
    QVERIFY(window.loadFromPath(path));
    window.setReducedMotion(false);
    QTest::mouseClick(window.findChild<QPushButton *>("exchangeButton"), Qt::LeftButton);
    QCOMPARE(window.session().discarded().size(), 0);
    QCOMPARE(pile->count(), 0);
    QTest::qWait(480);
    capture(&window, "exchange-collect");
    QTest::qWait(480);
    capture(&window, "exchange-to-deck");
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 2500);
    QCOMPARE(pile->count(), 0);
    QVERIFY(window.session().handHasMove());
}

void UiTests::edgeCameraKeepsPlacement() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    window.beginGame({"A"}, 5, 42);
    QTest::qWait(40);
    auto *view = window.findChild<BoardView *>("boardView");
    auto *card = window.findChild<HandCard *>("handCard0");
    const auto move =
        window.session().board().legalPlacements(window.session().currentPlayer().hand[0]).first();
    QTest::mouseClick(card, Qt::LeftButton);
    for (int i = 0; i < move.rotation; ++i)
        QTest::mouseClick(window.findChild<QPushButton *>("rotateButton"), Qt::LeftButton);
    const auto shape = window.session().board().shape(move);
    const QPointF world((move.origin.x + shape.width / 2.0) * 24, (move.origin.y + shape.height / 2.0) * 24);
    view->centerOn(world - QPointF((view->viewport()->width() / 2.0 - 34) / view->transform().m11(), 0));
    const QPoint point = placementPoint(window, move);
    const QPoint global = view->viewport()->mapToGlobal(point);
    window.setReducedMotion(false);
    QTest::mousePress(card, Qt::LeftButton, Qt::NoModifier, card->rect().center());
    QMouseEvent event(QEvent::MouseMove, QPointF(card->mapFromGlobal(global)), QPointF(global), Qt::NoButton,
                      Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(card, &event);
    QVERIFY(window.findChild<CardMotion *>("cardMotion")->dragging());
    const auto before = view->mapToScene(view->viewport()->rect().center());
    QTest::qWait(760);
    QVERIFY(view->mapToScene(view->viewport()->rect().center()) != before);
    capture(&window, "edge-camera-drag");
    QTest::mouseRelease(card, Qt::LeftButton, Qt::NoModifier, card->mapFromGlobal(global));
    QCOMPARE(window.session().board().placements().size(), 2);
    QCOMPARE(window.session().board().placements().last().origin, move.origin);
    QCOMPARE(window.session().board().placements().last().rotation, move.rotation);
    QTRY_VERIFY_WITH_TIMEOUT(!window.animationBusy(), 2000);
    window.setReducedMotion(true);
    window.beginGame({"A"}, 5, 42);
    QTest::mouseClick(card, Qt::LeftButton);
    const auto center = view->mapToScene(view->viewport()->rect().center());
    QTest::mouseMove(view->viewport(),
                     QPoint(view->viewport()->width() - 20, view->viewport()->height() / 2));
    QTest::qWait(700);
    QCOMPARE(view->mapToScene(view->viewport()->rect().center()), center);
}

void UiTests::menuClickAndWind() {
    MainWindow window(false);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *backdrop = window.findChild<MenuBackdrop *>();
    auto *title = window.findChild<PlayfulTitle *>();
    for (int i = 0; i < 8; ++i)
        QTest::mouseClick(title, Qt::LeftButton);
    QTest::qWait(150);
    QVERIFY(title->feedbackScale() > 1.05 && title->feedbackScale() < 1.35);
    backdrop->setReducedMotion(true);
    backdrop->setReducedMotion(false);
    for (int head = 0; head < 2; ++head) {
        const QPoint point = backdrop->headRect(head).center().toPoint();
        for (int i = 0; i < 8; ++i)
            QTest::mouseClick(backdrop, Qt::LeftButton, Qt::NoModifier, point);
        QTest::qWait(150);
        QVERIFY(backdrop->headScale(head) > 1.05 && backdrop->headScale(head) < 1.35);
        capture(&window, QString("head-tap-%1").arg(head));
    }
    QTest::qWait(950);
    QVERIFY(title->feedbackScale() >= .92 && title->feedbackScale() <= 1.09);
    QVERIFY(backdrop->headScale(0) >= .92 && backdrop->headScale(0) <= 1.09);
    QVERIFY(backdrop->headScale(1) >= .92 && backdrop->headScale(1) <= 1.09);
    QTRY_VERIFY_WITH_TIMEOUT(backdrop->weed().active && backdrop->weed().position.x() > 200, 6000);
    QPoint hold = backdrop->weedCenter().toPoint();
    QTest::mousePress(backdrop, Qt::LeftButton, Qt::NoModifier, hold);
    QVERIFY(backdrop->weed().held);
    QTest::qWait(300);
    QVERIFY(QLineF(backdrop->weedCenter(), hold).length() < 2);
    hold += QPoint(200, -70);
    QMouseEvent carry(QEvent::MouseMove, QPointF(hold), QPointF(backdrop->mapToGlobal(hold)), Qt::NoButton,
                      Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(backdrop, &carry);
    capture(&window, "wind-held");
    QTest::qWait(30);
    const QPoint toss = hold + QPoint(-110, -30);
    QMouseEvent fling(QEvent::MouseMove, QPointF(toss), QPointF(backdrop->mapToGlobal(toss)), Qt::NoButton,
                      Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(backdrop, &fling);
    QTest::mouseRelease(backdrop, Qt::LeftButton, Qt::NoModifier, toss);
    QVERIFY(!backdrop->weed().held);
    QVERIFY(backdrop->weed().velocity.x() < -100);
    QTest::qWait(1400);
    QVERIFY(backdrop->weed().velocity.x() > 0);
    capture(&window, "wind-returning-right");
    QTest::mousePress(backdrop, Qt::LeftButton, Qt::NoModifier, backdrop->weedCenter().toPoint());
    QVERIFY(backdrop->weed().held);
    window.setReducedMotion(true);
    QVERIFY(!backdrop->weed().held);
    QVERIFY(QWidget::mouseGrabber() != backdrop);
    QTest::mousePress(backdrop, Qt::LeftButton, Qt::NoModifier, backdrop->weedCenter().toPoint());
    QVERIFY(backdrop->weed().held);
    window.beginGame({"A"}, 5, 42);
    QVERIFY(!backdrop->weed().held);
    QVERIFY(QWidget::mouseGrabber() != backdrop);
    auto *deck = window.findChild<DeckWidget *>("deckWidget");
    auto *discard = window.findChild<DeckWidget *>("discardPile");
    QVERIFY(deck->x() < 50);
    QVERIFY(discard->x() > window.width() - discard->width() - 50);
    QVERIFY(deck->y() > window.height() - deck->height() - 50);
    QCOMPARE(deck->y(), discard->y());
    Tumbleweed physics;
    physics.launch();
    physics.position = {700, 300};
    physics.held = true;
    physics.step(.05);
    QCOMPARE(physics.position, QPointF(700, 300));
    physics.toss({-900, -900});
    QCOMPARE(physics.velocity, QPointF(-620, -620));
    const qreal before = physics.position.x();
    physics.step(.05);
    QVERIFY(physics.position.x() < before);
    for (int i = 0; i < 160; ++i)
        physics.step(.05);
    QVERIFY(physics.velocity.x() > 200);
    QVERIFY(physics.position.x() > before);
}

void UiTests::titleBurstsWeeds() {
    MainWindow window(false);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *backdrop = window.findChild<MenuBackdrop *>();
    auto *title = window.findChild<PlayfulTitle *>();
    const QPoint click = title->rect().center();
    QTest::mouseClick(title, Qt::LeftButton, Qt::NoModifier, click);
    QCOMPARE(backdrop->weedCount(), 2);
    QCOMPARE(backdrop->weed(1).scale(), 0.0);
    QVERIFY(QLineF(backdrop->weedCenter(1), title->mapTo(backdrop, click)).length() < 2);
    const qreal speed = QLineF(QPointF(), backdrop->weed(1).velocity).length();
    QVERIFY(speed >= 360 && speed <= 680);
    QTest::qWait(60);
    QVERIFY(backdrop->weed(1).scale() > 0 && backdrop->weed(1).scale() < 1);
    capture(&window, "title-weed-appearing");
    QTest::qWait(180);
    QCOMPARE(backdrop->weed(1).scale(), 1.0);
    backdrop->burstWeed(QPointF(backdrop->width() * .25, backdrop->height() * .65));
    QTest::qWait(220);
    const QPoint hold = backdrop->weedCenter(2).toPoint();
    QCOMPARE(window.childAt(backdrop->mapTo(&window, hold)), backdrop);
    QTest::mousePress(backdrop, Qt::LeftButton, Qt::NoModifier, hold);
    QVERIFY(backdrop->weed(2).held);
    QTest::qWait(90);
    QVERIFY(QLineF(backdrop->weedCenter(2), hold).length() < 2);
    QTest::mouseRelease(backdrop, Qt::LeftButton, Qt::NoModifier, hold);
    QVERIFY(!backdrop->weed(2).held);
    for (int i = 0; i < 32; ++i)
        QTest::mouseClick(title, Qt::LeftButton);
    QCOMPARE(backdrop->weedCount(), 25);
    QTest::qWait(220);
    capture(&window, "title-weed-burst");
    window.setReducedMotion(true);
    QCOMPARE(backdrop->weedCount(), 1);
    QTest::mouseClick(title, Qt::LeftButton);
    QCOMPARE(backdrop->weedCount(), 1);
    QVERIFY(QWidget::mouseGrabber() != backdrop);
}

void UiTests::cameraChangeBeforeDrag() {
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    window.beginGame({"A"}, 5, 42);
    QTest::qWait(40);
    auto *view = window.findChild<BoardView *>("boardView");
    auto *card = window.findChild<HandCard *>("handCard0");
    const auto moves = window.session().board().legalPlacements(window.session().currentPlayer().hand[0]);
    const auto move = moves.first();
    QTest::mouseClick(card, Qt::LeftButton);
    for (int i = 0; i < move.rotation; ++i)
        QTest::mouseClick(window.findChild<QPushButton *>("rotateButton"), Qt::LeftButton);
    const QPoint pointer = placementPoint(window, move);
    view->trackPointer(pointer);
    view->centerOn(view->mapToScene(view->viewport()->rect().center()) + QPointF(72, 0));
    const auto shape = window.session().board().shape(move);
    const QPointF world = view->mapToScene(pointer) - QPointF(shape.width * 12, shape.height * 12);
    const Cell expected{qRound(world.x() / 72) * 3, qRound(world.y() / 72) * 3};
    QSignalSpy preview(view, &BoardView::previewChanged);
    view->setInteractiveDrag(true);
    view->trackPointer(pointer);
    QVERIFY(!preview.isEmpty());
    QCOMPARE(preview.last()[0].toInt(), expected.x);
    QCOMPARE(preview.last()[1].toInt(), expected.y);
    QVERIFY(!(expected == move.origin));
    view->setInteractiveDrag(false);
}

void UiTests::embeddedPanelsAndBounce() {
    TapBounce bounce(nullptr, [] {});
    for (int i = 0; i < 8; ++i)
        bounce.tap(false);
    QCOMPARE(bounce.scale(), 1.0);
    bounce.advance(.016);
    QVERIFY(bounce.scale() > 1 && bounce.scale() < 1.06);
    for (int i = 0; i < 8; ++i)
        bounce.advance(.03);
    QVERIFY(bounce.scale() < 1.35 && bounce.scale() > 1.1);
    const qreal before = bounce.scale();
    bounce.advance(.03);
    QVERIFY(bounce.scale() < before);
    qreal low = 2, high = 0;
    for (int i = 0; i < 1000; ++i) {
        bounce.advance(.01);
        low = qMin(low, bounce.scale());
        high = qMax(high, bounce.scale());
        QVERIFY(bounce.scale() >= .92 && bounce.scale() <= 1.35);
    }
    QVERIFY(high - low > .1);
    bounce.reset();
    bounce.tap(true);
    QCOMPARE(bounce.scale(), 1.0);
    MainWindow window(false);
    window.setReducedMotion(true);
    window.show();
    QTest::qWait(40);
    QTest::mouseClick(window.findChild<QPushButton *>("menuSettingsButton"), Qt::LeftButton);
    auto *settings = window.findChild<EmbeddedDialog *>("settingsDialog");
    QVERIFY(settings && settings->isVisible());
    QVERIFY(!settings->isWindow());
    QVERIFY(settings->window() == &window);
    QVERIFY(EmbeddedDialog::isOpen(&window));
    window.resize(1060, 760);
    QTest::qWait(30);
    QVERIFY(window.rect().contains(QRect(settings->mapTo(&window, QPoint()), settings->size())));
    capture(&window, "embedded-settings");
    for (int i = 0; i < 30; ++i) {
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
        QVERIFY(settings->isAncestorOf(QApplication::focusWidget()));
    }
    QTest::keyClick(settings, Qt::Key_Escape);
    QVERIFY(!settings->isVisible());
    QTest::mouseClick(window.findChild<QPushButton *>("menuRulesButton"), Qt::LeftButton);
    auto *rules = window.findChild<EmbeddedDialog *>("rulesDialog");
    QVERIFY(rules && rules->isVisible() && !rules->isWindow());
    QTest::mouseClick(rules->findChild<QPushButton *>("fullRulesButton"), Qt::LeftButton);
    auto *details = window.findChild<QPushButton *>("closeFullRules")->parentWidget();
    QVERIFY(details->isVisible() && !details->isWindow());
    QTest::keyClick(details, Qt::Key_Escape);
    QVERIFY(rules->isVisible());
    rules->reject();
    QTest::qWait(20);
    window.beginGame({"A", "B"}, 5, 42);
    QTest::qWait(30);
    auto *reveal = window.findChild<QPushButton *>("revealHandButton");
    QVERIFY(reveal->width() >= reveal->sizeHint().width());
    capture(&window, "large-handoff");
    QTest::mouseClick(reveal, Qt::LeftButton);
    auto *hand = window.findChild<HandCard *>("handCard0");
    QTest::mouseClick(hand, Qt::LeftButton);
    const qreal rotation = hand->angle();
    const int turn = window.session().turn();
    QTest::mouseClick(window.findChild<QPushButton *>("tableMenuButton"), Qt::LeftButton);
    auto *menu = window.findChild<EmbeddedDialog *>("tableMenuPanel");
    QVERIFY(menu && menu->isVisible() && !menu->isWindow());
    QTest::keyClick(&window, Qt::Key_R);
    QCOMPARE(hand->angle(), rotation);
    QCOMPARE(window.session().turn(), turn);
    capture(&window, "embedded-table-menu");
    QTest::mouseClick(menu->findChild<QPushButton *>("logActionButton"), Qt::LeftButton);
    QVERIFY(!menu->isVisible());
    auto *log = window.findChild<QPushButton *>("closeLogButton")->parentWidget();
    QVERIFY(log->isVisible() && !log->isWindow());
    QTest::keyClick(log, Qt::Key_Escape);
    QVERIFY(!EmbeddedDialog::isOpen(&window));
    window.findChild<QAction *>("homeAction")->trigger();
    QTest::qWait(30);
    QTest::mouseClick(window.findChild<QPushButton *>("loversModeButton"), Qt::LeftButton);
    QTest::mouseClick(window.findChild<QPushButton *>("menuRulesButton"), Qt::LeftButton);
    auto *lovers = window.findChild<EmbeddedDialog *>("bandidaRulesDialog");
    QVERIFY(lovers && lovers->isVisible() && !lovers->isWindow());
    QVERIFY(window.rect().contains(QRect(lovers->mapTo(&window, QPoint()), lovers->size())));
    capture(&window, "embedded-lovers-rules");
    lovers->reject();
    QTest::mouseClick(window.findChild<QPushButton *>("startGameButton"), Qt::LeftButton);
    auto *confirmation = window.findChild<EmbeddedDialog *>("newGameConfirm");
    QVERIFY(confirmation && confirmation->isVisible() && !confirmation->isWindow());
    QTest::mouseClick(confirmation->findChild<QPushButton *>("keepGameButton"), Qt::LeftButton);
    QCOMPARE(window.session().turn(), turn);
}

QTEST_MAIN(UiTests)
#include "ui_tests.moc"
