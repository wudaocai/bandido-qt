#include "main_window.h"
#include "board_view.h"
#include "table_widgets.h"
#include "rules_dialog.h"
#include "scene_effects.h"
#include "menu_ambience.h"
#include "storage/save_repository.h"
#include <QApplication>
#include <QCloseEvent>
#include <QResizeEvent>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include "embedded_dialog.h"
#include <QPushButton>
#include <QRandomGenerator>
#include <QShortcut>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QCheckBox>
#include <QSignalBlocker>
#include <cmath>

namespace bandido {
MainWindow::MainWindow(bool automaticSaves, QWidget *parent)
    : QMainWindow(parent), catalog_(Catalog::loadDefault()), session_(catalog_),
      automaticSaves_(automaticSaves) {
    qApp->setProperty("reducedMotion", false);
    setWindowTitle(QStringLiteral("班迪多 & 班迪妲 · 地道大逃亡"));
    setFont(QFont(gameFontFamily(), 11));
    setWindowIcon(QIcon(":/bandido/ui/app_icon.png"));
    resize(1320, 900);
    setMinimumSize(1060, 760);
    setStyleSheet(tableStyle());
    pages_ = new QStackedWidget;
    pages_->addWidget(buildMenu());
    pages_->addWidget(buildGame());
    setCentralWidget(pages_);
    sceneSlide_ = new SceneSlide(pages_);
    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] {
        if (pages_->currentIndex() == 1 && !animationBusy_ && !QApplication::activeModalWidget() &&
            !EmbeddedDialog::isOpen(this))
            session_.addPlaySecond();
    });
    timer->start(1000);
    auto shortcut = [&](const QString &key, auto action) {
        auto *command = new QShortcut(QKeySequence(key), this);
        connect(command, &QShortcut::activated, this, [this, key, action] {
            if (EmbeddedDialog::isOpen(this)) {
                if (key == "Escape") {
                    const auto panels = findChildren<EmbeddedDialog *>();
                    for (auto it = panels.crbegin(); it != panels.crend(); ++it)
                        if ((*it)->isVisible()) {
                            (*it)->reject();
                            break;
                        }
                }
                return;
            }
            action();
        });
    };
    shortcut("R", [this] { rotate(1); });
    shortcut("E", [this] { rotate(1); });
    shortcut("Q", [this] { rotate(-1); });
    shortcut("Escape", [this] { cancelSelection(); });
    shortcut("Return", [this] { commitPlacement(); });
    shortcut("Enter", [this] { commitPlacement(); });
    for (int index = 0; index < 3; ++index)
        shortcut(QString::number(index + 1), [this, index] { selectHand(index); });
    shortcut("Ctrl+S", [this] { autosave(); });
    statusBar()->hide();
    connect(statusBar(), &QStatusBar::messageChanged, this,
            [this](const QString &message) { statusBar()->setVisible(!message.isEmpty()); });
}

void MainWindow::startFromMenu() {
    bool valid = true;
    const quint32 seed = seedInput_->text().isEmpty() ? QRandomGenerator::global()->generate()
                                                      : seedInput_->text().toUInt(&valid);
    if (!valid) {
        statusBar()->showMessage(QStringLiteral("种子应在 0 到 4294967295 之间。"));
        return;
    }
    QStringList names;
    for (int index = 0; index < playerCount_->value(); ++index) {
        const auto name = names_.at(index)->text().trimmed();
        names.append(name.isEmpty() ? QStringLiteral("玩家 %1").arg(index + 1) : name);
    }
    const int difficulty = difficulty_->currentIndex() == 0 ? 5 : 6;
    const auto start = [this, names, difficulty, seed] {
        if (menuMode_ != GameMode::Bandido) {
            const auto mode = menuMode_;
            auto *intro = showBandidaRules();
            connect(intro, &QDialog::accepted, this,
                    [this, names, difficulty, seed, mode] { beginGame(names, difficulty, seed, mode); });
            return;
        }
        auto *intro = new RulesDialog(catalog_, art_, true, this);
        intro->setAttribute(Qt::WA_DeleteOnClose);
        connect(intro, &QDialog::accepted, this,
                [this, names, difficulty, seed] { beginGame(names, difficulty, seed); });
        intro->open();
    };
    if (!session_.started() || session_.outcome() != Outcome::Playing) {
        start();
        return;
    }
    auto *confirm = new EmbeddedDialog(this);
    confirm->setObjectName("newGameConfirm");
    confirm->setAttribute(Qt::WA_DeleteOnClose);
    confirm->resize(560, 260);
    auto *layout = new QVBoxLayout(confirm);
    layout->setContentsMargins(42, 36, 42, 36);
    layout->addWidget(tableLabel(QStringLiteral("开始新的冒险？"), 23));
    layout->addWidget(tableLabel(QStringLiteral("当前自动存档将被替换，已导出的存档保留。"), 14));
    auto *choices = new QHBoxLayout;
    auto *back = tableButton(QStringLiteral("继续这局"), "keepGameButton");
    auto *next = tableButton(QStringLiteral("开始新局"), "replaceGameButton", true);
    choices->addWidget(back);
    choices->addWidget(next);
    layout->addLayout(choices);
    connect(back, &QPushButton::clicked, confirm, &QDialog::reject);
    connect(next, &QPushButton::clicked, confirm, &QDialog::accept);
    connect(confirm, &QDialog::accepted, this, start);
    confirm->open();
}

void MainWindow::beginGame(const QStringList &names, int difficulty, quint32 seed, GameMode mode) {
    if (sceneSlide_)
        sceneSlide_->cancel();
    cancelMotion();
    victoryEffect_->cancel();
    presentedOutcomeTurn_ = -1;
    mapSelection_.clear();
    partnerSide_ = 6;
    session_.start(names, difficulty, seed, mode);
    refreshGame();
    autosave();
    changeScene(1, [this] {
        boardView_->fitBoard();
        positionTableObjects();
        if (reducedMotion_ || !isVisible()) {
            emit presentationFinished();
            return;
        }
        openingMotion();
    });
}

void MainWindow::refreshGame(bool handoff) {
    if (!session_.started())
        return;
    const auto &shown = session_;
    findChild<QLabel *>("gameBrand")->setText(modeTitle(shown.mode()));
    selectedIndex_ = -1;
    rotation_ = 0;
    positionChosen_ = false;
    previewValid_ = false;
    const bool playing = shown.outcome() == Outcome::Playing;
    if (handoff)
        handVisible_ = shown.players().size() == 1 || !playing;
    summary_->setText(QStringLiteral("%1  ·  第 %2 回合").arg(shown.currentPlayer().name).arg(shown.turn()));
    summary_->setToolTip(
        QStringLiteral("%1 出口开局 · 种子 %2").arg(shown.board().difficulty()).arg(shown.seed()));
    exitsLabel_->setText(QStringLiteral("出口 %1").arg(shown.board().exits().size()));
    exitsLabel_->setToolTip(QStringLiteral("剩余出口"));
    deckWidget_->setCount(shown.deckSize());
    deckWidget_->setBack(art_.back(shown.mode() != GameMode::Bandido));
    refreshDiscardPile();
    for (int index = 0; index < seats_.size(); ++index) {
        auto *seat = seats_.at(index);
        seat->setVisible(shown.players().size() > 1 && index < shown.players().size());
        if (index >= shown.players().size())
            continue;
        seat->setText(QStringLiteral("%1  %2").arg(index == shown.currentPlayerIndex() ? QStringLiteral("●")
                                                                                       : QStringLiteral("○"),
                                                   shown.players().at(index).name));
        seat->setStyleSheet(index == shown.currentPlayerIndex()
                                ? "color:#663b28; background:#efcd88; border-radius:12px; padding:5px 16px;"
                                : "color:#92775a; padding:5px 16px;");
    }
    resultPanel_->setVisible(!playing && presentedOutcomeTurn_ == session_.turn());
    handPages_->setVisible(playing);
    deckWidget_->setVisible(playing);
    outcome_->setText(shown.outcome() == Outcome::Won
                          ? (shown.mode() == GameMode::Escape || shown.mode() == GameMode::Lovers
                                 ? QStringLiteral("自由啦！")
                                 : QStringLiteral("逮到啦！一起赢了！"))
                          : QStringLiteral("差一点点！"));
    outcome_->setToolTip(shown.outcomeReason());
    boardView_->showBoard(&shown.board());
    confirmButton_->setEnabled(false);
    actionStrip_->hide();
    instruction_->clear();
    instruction_->setStyleSheet("color:#93533b;");
    QStringList recent;
    const auto &history = session_.history();
    const int historyEnd = history.size();
    for (int index = qMax(0, historyEnd - 4); index < historyEnd; ++index)
        recent.append(history.at(index).toObject().value("label").toString());
    events_->setText(QStringLiteral("最近行动\n") + recent.join('\n'));
    handoffLabel_->setText(shown.currentPlayer().name);
    refreshHand();
    refreshTurnActions();
    positionTableObjects();
    checkBlockedHand();
}

void MainWindow::refreshHand() {
    handPages_->setCurrentIndex(handVisible_ ? 0 : 1);
    const auto &shown = session_;
    ensureHandCards(shown.currentPlayer().hand.size());
    for (int index = 0; index < handCards_.size(); ++index) {
        auto *card = handCards_.at(index);
        card->setVisible(index < shown.currentPlayer().hand.size());
        card->setFaceVisible(true);
        card->setChecked(index == selectedIndex_);
        card->setEnabled(!animationBusy_ && shown.outcome() == Outcome::Playing);
        if (index >= shown.currentPlayer().hand.size())
            continue;
        const auto &definition =
            shown.board().definition({shown.currentPlayer().hand.at(index), {}, 0, partnerSide_});
        card->setFanAngle(qBound(-22.0, (index - (shown.currentPlayer().hand.size() - 1) / 2.0) * 9, 22.0));
        card->setCardFace(art_.face(definition), index == selectedIndex_ ? rotation_ : 0);
        card->setToolTip(
            cardToolTip(shown.board().cardInfo({shown.currentPlayer().hand.at(index), {}, 0, partnerSide_})));
        card->setReducedMotion(reducedMotion_);
    }
}

void MainWindow::updateHandSelection() {
    for (int index = 0; index < session_.currentPlayer().hand.size(); ++index) {
        auto *card = handCards_.at(index);
        card->setChecked(index == selectedIndex_);
        card->setCardFace(art_.face(session_.board().definition(
                              {session_.currentPlayer().hand.at(index), {}, 0, partnerSide_})),
                          index == selectedIndex_ ? rotation_ : 0, true);
    }
    actionStrip_->setVisible(selectedIndex_ >= 0);
    refreshTurnActions();
}

void MainWindow::selectHand(int index) {
    if (EmbeddedDialog::isOpen(this) || animationBusy_ || draggingIndex_ >= 0 ||
        pages_->currentIndex() != 1 || !session_.started() || !handVisible_ ||
        session_.outcome() != Outcome::Playing || index < 0 || index >= session_.currentPlayer().hand.size())
        return;
    if (session_.phase() == TurnPhase::MapRemoval)
        return;
    if (session_.phase() == TurnPhase::AlarmDiscard) {
        discardHandCard(index);
        return;
    }
    if (session_.phase() == TurnPhase::AlarmPlacement &&
        session_.currentPlayer().hand.at(index) != session_.forcedCard())
        return;
    if (selectedIndex_ != index)
        rotation_ = 0;
    selectedIndex_ = index;
    positionChosen_ = false;
    previewValid_ = false;
    boardView_->setLocked(false);
    boardView_->selectCard(session_.currentPlayer().hand.at(index), rotation_, partnerSide_);
    confirmButton_->setEnabled(false);
    instruction_->clear();
    updateHandSelection();
}
void MainWindow::rotate(int delta) {
    if (EmbeddedDialog::isOpen(this) || animationBusy_ || pages_->currentIndex() != 1 || selectedIndex_ < 0)
        return;
    rotation_ = (rotation_ + delta + 4) % 4;
    boardView_->selectCard(session_.currentPlayer().hand.at(selectedIndex_), rotation_, partnerSide_);
    updateHandSelection();
    if (draggingIndex_ >= 0) {
        motion_->rotateDrag(rotation_, reducedMotion_);
        moveInteractiveDrag(lastDragPoint_);
    }
}
void MainWindow::cancelSelection() {
    if (!boardView_ || animationBusy_)
        return;
    if (draggingIndex_ >= 0) {
        for (auto *card : handCards_)
            card->cancelDrag();
        endInteractiveDrag(lastDragPoint_, false);
        return;
    }
    selectedIndex_ = -1;
    positionChosen_ = false;
    boardView_->cancelPreview();
    confirmButton_->setEnabled(false);
    actionStrip_->hide();
    if (session_.started())
        updateHandSelection();
}

void MainWindow::commitPlacement() {
    if (animationBusy_ || (draggingIndex_ >= 0 && !dragEnding_) || QApplication::activeModalWidget() ||
        EmbeddedDialog::isOpen(this) || !positionChosen_ || !previewValid_ || selectedIndex_ < 0)
        return;
    const auto oldHand = session_.currentPlayer().hand;
    const int oldDiscardCount = session_.discarded().size();
    const int owner = session_.currentPlayerIndex();
    QVector<QRectF> oldRects;
    QVector<qreal> oldAngles;
    for (int index = 0; index < oldHand.size(); ++index) {
        oldRects.append(handRect(index));
        oldAngles.append(handCards_.at(index)->angle());
    }
    const int played = selectedIndex_;
    const auto image = art_.face(session_.board().definition({oldHand.at(played), {}, 0, partnerSide_}));
    const bool dragged = draggingIndex_ >= 0;
    const auto from = dragged ? motion_->dragRect() : handRect(played);
    const qreal angle = dragged ? motion_->dragAngle() : handCards_.at(played)->angle();
    QString error;
    if (!session_.play(played, selectedOrigin_, rotation_, &error, partnerSide_)) {
        instruction_->setText(error);
        return;
    }
    motion_->endDrag();
    draggingIndex_ = -1;
    boardView_->setInteractiveDrag(false);
    refreshGame();
    gamePage_->layout()->activate();
    autosave();
    const auto placement = session_.board().placements().last();
    const auto target = boardView_->cardBodyRect(placement, gamePage_);
    QVector<CardFlight> flights{{image, from, target, 0, dragged ? 230 : 360, false, angle,
                                 angle + std::remainder(placement.rotation * 90.0 - angle, 360.0)}};
    QVector<int> hidden;
    if (session_.players().size() == 1 && session_.outcome() == Outcome::Playing) {
        const auto &hand = session_.currentPlayer().hand;
        for (int index = 0; index < hand.size(); ++index) {
            hidden.append(index);
            const int oldIndex = oldHand.indexOf(hand.at(index));
            flights.append({art_.face(catalog_.card(hand.at(index))),
                            oldIndex < 0 ? deckRect() : oldRects.at(oldIndex), handRect(index),
                            oldIndex < 0 ? 360 : 0, oldIndex < 0 ? 620 : 330, oldIndex < 0,
                            oldIndex < 0 ? -8.0 : oldAngles.at(oldIndex), handCards_.at(index)->angle()});
        }
    } else if (session_.players().size() > 1 && session_.outcome() == Outcome::Playing) {
        bool drew = false;
        for (int id : session_.players().at(owner).hand)
            drew = drew || !oldHand.contains(id);
        if (drew)
            flights.append({art_.back(session_.mode() != GameMode::Bandido), deckRect(),
                            widgetRect(seats_.at(owner), seats_.at(owner)->rect()), 360, 550, false, -8});
    }
    appendDiscardFlights(flights, oldDiscardCount);
    runMotion(std::move(flights), hidden, 0, true, oldDiscardCount);
}

void MainWindow::exchangeHand() {
    if (EmbeddedDialog::isOpen(this) || animationBusy_ || !handVisible_)
        return;
    const int owner = session_.currentPlayerIndex();
    const int oldDiscardCount = session_.discarded().size();
    QVector<CardFlight> returning;
    const auto &old = session_.currentPlayer().hand;
    const int collected = qMax(0, old.size() - 1) * 70 + 420;
    const int refillDelay = collected + qMax(0, old.size() - 1) * 80 + 450 + 160;
    for (int index = 0; index < old.size(); ++index) {
        const auto face = session_.players().size() == 1
                              ? art_.face(session_.board().definition({old.at(index), {}, 0, partnerSide_}))
                              : art_.back(session_.mode() != GameMode::Bandido);
        const int returnDelay = collected + index * 80;
        returning.append({face, handRect(index), discardRect(), index * 70, 420, false,
                          handCards_.at(index)->angle(), 0, false, returnDelay});
        returning.append(
            {face, discardRect(), deckRect().translated(-5, 7), returnDelay, 450, true, 0, -8, true});
    }
    QString error;
    if (!session_.exchange(&error)) {
        instruction_->setText(error);
        return;
    }
    refreshGame();
    autosave();
    QVector<int> hidden;
    if (handVisible_ && session_.outcome() == Outcome::Playing) {
        for (int index = 0; index < session_.currentPlayer().hand.size(); ++index) {
            hidden.append(index);
            returning.append({art_.face(catalog_.card(session_.currentPlayer().hand.at(index))), deckRect(),
                              handRect(index), refillDelay + index * 150, 650, true, -8,
                              handCards_.at(index)->angle()});
        }
    } else if (session_.outcome() == Outcome::Playing) {
        for (int index = 0; index < session_.players().at(owner).hand.size(); ++index)
            returning.append({art_.back(session_.mode() != GameMode::Bandido), deckRect(),
                              widgetRect(seats_.at(owner), seats_.at(owner)->rect()),
                              refillDelay + index * 150, 650, false, -8});
    }
    runMotion(std::move(returning), hidden, 0, false, oldDiscardCount);
}
void MainWindow::revealHand() {
    if (animationBusy_ || !session_.started())
        return;
    const auto source = widgetRect(handoffBack_, handoffBack_->rect());
    handVisible_ = true;
    refreshGame(false);
    gamePage_->layout()->activate();
    revealMotion(source);
}
void MainWindow::autosave() {
    if (!automaticSaves_ || !session_.started())
        return;
    const auto path = SaveRepository::defaultPath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QString error;
    if (!SaveRepository::save(path, session_, &error))
        statusBar()->showMessage(QStringLiteral("自动保存失败：%1").arg(error));
    else
        continueButton_->setEnabled(true);
}
void MainWindow::closeEvent(QCloseEvent *event) {
    sceneSlide_->cancel();
    victoryEffect_->cancel();
    cancelMotion();
    autosave();
    QMainWindow::closeEvent(event);
}
void MainWindow::resizeEvent(QResizeEvent *event) {
    QMainWindow::resizeEvent(event);
    if (motion_ && motion_->dragging()) {
        cancelMotion();
        if (session_.started())
            refreshGame(false);
    }
    if (motion_ && animationBusy_) {
        if (motion_->busy())
            motion_->finish();
        else {
            cancelMotion();
            if (session_.started())
                refreshGame(false);
            emit presentationFinished();
        }
    }
    if (sceneSlide_ && sceneSlide_->busy())
        sceneSlide_->finish();
    if (motion_ && motion_->busy())
        motion_->finish();
    if (animationBusy_ && session_.started() && session_.outcome() != Outcome::Playing)
        victoryEffect_->finish();
    positionTableObjects();
}
bool MainWindow::saveToPath(const QString &path) {
    QString error;
    const bool ok = SaveRepository::save(path, session_, &error);
    statusBar()->showMessage(ok ? QStringLiteral("对局已保存。") : QStringLiteral("保存失败：%1").arg(error),
                             8000);
    return ok;
}
bool MainWindow::loadFromPath(const QString &path) {
    QString error;
    if (!SaveRepository::load(path, &session_, &error)) {
        statusBar()->showMessage(QStringLiteral("读取失败：%1").arg(error), 12000);
        return false;
    }
    cancelMotion();
    victoryEffect_->cancel();
    presentedOutcomeTurn_ = -1;
    mapSelection_.clear();
    refreshGame();
    changeScene(1, [this] {
        boardView_->fitBoard();
        presentOutcome();
    });
    return true;
}
void MainWindow::showRules() {
    if ((pages_->currentIndex() == 1 ? session_.mode() : menuMode_) != GameMode::Bandido) {
        showBandidaRules();
        return;
    }
    auto *dialog = new RulesDialog(catalog_, art_, false, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}
void MainWindow::setReducedMotion(bool reduced) {
    reducedMotion_ = reduced;
    qApp->setProperty("reducedMotion", reduced);
    findChild<MenuBackdrop *>()->setReducedMotion(reduced);
    findChild<PlayfulTitle *>()->setReducedMotion(reduced);
    if (reduced && sceneSlide_ && sceneSlide_->busy())
        sceneSlide_->finish();
    for (auto *card : handCards_)
        card->setReducedMotion(reduced);
    boardView_->setReducedMotion(reduced);
    if (reduced && motion_ && motion_->dragging()) {
        motion_->rotateDrag(rotation_, true);
        moveInteractiveDrag(lastDragPoint_);
    }
    if (auto *check = findChild<QCheckBox *>("reducedMotionCheck")) {
        const QSignalBlocker blocker(check);
        check->setChecked(reduced);
    }
    if (reduced && motion_ && animationBusy_) {
        if (motion_->busy())
            motion_->finish();
        else {
            cancelMotion();
            if (session_.started())
                refreshGame(false);
            emit presentationFinished();
        }
    }
    if (reduced && session_.started() && presentedOutcomeTurn_ == session_.turn() &&
        session_.outcome() == Outcome::Won)
        victoryEffect_->finish();
}
} // namespace bandido
