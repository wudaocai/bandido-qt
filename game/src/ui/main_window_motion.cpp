#include "main_window.h"
#include "table_widgets.h"
#include "board_view.h"
#include "scene_effects.h"
#include <QStackedWidget>
#include <QLayout>
#include <QPropertyAnimation>
#include <QLabel>
#include <QPushButton>
#include <cmath>

namespace bandido {
QRectF MainWindow::widgetRect(QWidget *widget, QRect local) const {
    return QRectF(widget->mapTo(gamePage_, local.topLeft()), local.size());
}
QRectF MainWindow::handRect(int index) const {
    return widgetRect(handCards_.at(index), handCards_.at(index)->bodyRect().toAlignedRect());
}
QRectF MainWindow::deckRect() const {
    return widgetRect(deckWidget_, deckWidget_->cardRect());
}
QRectF MainWindow::discardRect() const {
    return widgetRect(discardWidget_, discardWidget_->cardRect());
}
void MainWindow::refreshDiscardPile(int count) {
    const auto &discarded = session_.discarded();
    if (count < 0)
        count = discarded.size();
    discardWidget_->setCount(count);
    discardWidget_->setBack(count ? art_.face(catalog_.card(discarded.at(count - 1))) : QPixmap{});
}
void MainWindow::appendDiscardFlights(QVector<CardFlight> &flights, int oldCount) {
    const auto &discarded = session_.discarded();
    for (int i = oldCount; i < discarded.size(); ++i)
        flights.append({art_.face(catalog_.card(discarded.at(i))), deckRect(), discardRect(),
                        380 + (i - oldCount) * 150, 560, true, -8, (i % 3 - 1) * 3.0});
}

void MainWindow::positionTableObjects() {
    if (!gamePage_ || !boardView_ || !motion_ || !deckWidget_)
        return;
    if (handPages_) {
        const auto count = session_.started() ? session_.currentPlayer().hand.size() : 3;
        auto *hand = handPages_->widget(0);
        const qreal gap = qMin(132.0, qMax(0.0, hand->width() - (2.0 * (deckWidget_->width() + 34) + 240)) /
                                          qMax(1, count - 1));
        const qreal arcBase = qMin(16.0, std::pow((count - 1) / 2.0, 2) * 4);
        for (int i = 0; i < count && i < handCards_.size(); ++i) {
            const qreal offset = i - (count - 1) / 2.0;
            handCards_.at(i)->move(qRound(hand->width() / 2.0 - 120 + offset * gap),
                                   qRound(qMin(16.0, offset * offset * 4) - arcBase));
        }
    }
    if (victoryEffect_)
        victoryEffect_->setGeometry(gamePage_->rect());
    if (resultPanel_) {
        const int width = qMin(860, gamePage_->width() - 80);
        resultPanel_->setGeometry((gamePage_->width() - width) / 2, gamePage_->height() - 210, width, 190);
        if (resultPanel_->isVisible())
            resultPanel_->raise();
    }
    const int pileY = gamePage_->height() - deckWidget_->height() - 24;
    deckWidget_->move(24, pileY);
    deckWidget_->raise();
    discardWidget_->move(gamePage_->width() - discardWidget_->width() - 24, pileY);
    discardWidget_->raise();
    motion_->setGeometry(gamePage_->rect());
    if (motion_->busy() || motion_->dragging())
        motion_->raise();
}

void MainWindow::cancelMotion() {
    ++presentationGeneration_;
    animationBusy_ = false;
    draggingIndex_ = -1;
    dragEnding_ = false;
    if (motion_)
        motion_->cancel();
    if (boardView_) {
        boardView_->setInteractiveDrag(false);
        boardView_->setInputEnabled(true);
        boardView_->setLastPlacementVisible(true);
    }
    for (auto *card : handCards_)
        card->cancelDrag();
    if (againButton_)
        againButton_->setEnabled(true);
}

void MainWindow::runMotion(QVector<CardFlight> cards, const QVector<int> &hiddenHands, int shuffleDuration,
                           bool hideLast, int visibleDiscards) {
    if (reducedMotion_ || !isVisible() || cards.isEmpty()) {
        animationBusy_ = false;
        boardView_->setInputEnabled(true);
        refreshGame(false);
        presentOutcome();
        emit presentationFinished();
        return;
    }
    animationBusy_ = true;
    boardView_->setInputEnabled(false);
    confirmButton_->setEnabled(false);
    swapButton_->setEnabled(false);
    againButton_->setEnabled(false);
    for (auto *card : handCards_)
        card->setEnabled(false);
    for (int index : hiddenHands)
        handCards_.at(index)->setFaceVisible(false);
    if (hideLast)
        boardView_->setLastPlacementVisible(false);
    instruction_->clear();
    if (visibleDiscards >= 0)
        refreshDiscardPile(visibleDiscards);
    motion_->play(std::move(cards), art_.back(session_.mode() != GameMode::Bandido), deckRect(),
                  shuffleDuration, [this] {
                      animationBusy_ = false;
                      boardView_->setInputEnabled(true);
                      boardView_->setLastPlacementVisible(true);
                      againButton_->setEnabled(true);
                      refreshGame(false);
                      presentOutcome();
                      emit presentationFinished();
                  });
}

void MainWindow::beginInteractiveDrag(int index, QPoint global) {
    if (animationBusy_ || !handVisible_)
        return;
    selectHand(index);
    if (selectedIndex_ != index)
        return;
    draggingIndex_ = index;
    lastDragPoint_ = global;
    auto *card = handCards_.at(index);
    const auto body = handRect(index);
    motion_->beginDrag(art_.face(session_.board().definition(
                           {session_.currentPlayer().hand.at(index), {}, 0, partnerSide_})),
                       body, card->angle());
    motion_->rotateDrag(rotation_, reducedMotion_);
    card->setFaceVisible(false);
    boardView_->setInteractiveDrag(true);
    moveInteractiveDrag(global);
}
void MainWindow::moveInteractiveDrag(QPoint global) {
    if (draggingIndex_ < 0)
        return;
    lastDragPoint_ = global;
    const auto pointer = boardView_->viewport()->mapFromGlobal(global);
    boardView_->trackPointer(pointer);
    QRectF body;
    if (boardView_->viewport()->rect().contains(pointer)) {
        body = boardView_->previewBodyRect(gamePage_);
    } else {
        const auto center = gamePage_->mapFromGlobal(global);
        body = QRectF(center - QPoint(116, 58), QSize(232, 116));
    }
    motion_->moveDrag(body, reducedMotion_);
}
void MainWindow::endInteractiveDrag(QPoint global, bool commit) {
    if (draggingIndex_ < 0)
        return;
    moveInteractiveDrag(global);
    const bool onBoard =
        boardView_->viewport()->rect().contains(boardView_->viewport()->mapFromGlobal(global));
    if (commit && onBoard && previewValid_) {
        boardView_->choosePreview();
        dragEnding_ = true;
        commitPlacement();
        dragEnding_ = false;
        if (draggingIndex_ >= 0)
            endInteractiveDrag(global, false);
        return;
    }
    const int index = draggingIndex_;
    const auto from = motion_->dragRect();
    const qreal angle = motion_->dragAngle();
    const auto face = art_.face(catalog_.card(session_.currentPlayer().hand.at(index)));
    handCards_.at(index)->setCardFace(face, 0);
    const auto to = handRect(index);
    const qreal target = angle + std::remainder(handCards_.at(index)->angle() - angle, 360.0);
    motion_->endDrag();
    draggingIndex_ = -1;
    boardView_->setInteractiveDrag(false);
    boardView_->cancelPreview();
    runMotion({{face, from, to, 0, 230, false, angle, target}}, {index});
}

void MainWindow::openingMotion() {
    QVector<CardFlight> cards;
    QVector<int> hidden;
    const bool single = session_.players().size() == 1;
    for (int player = 0; player < session_.players().size(); ++player) {
        for (int index = 0; index < session_.players().at(player).hand.size(); ++index) {
            const auto target =
                single ? handRect(index)
                       : widgetRect(seats_.at(player), seats_.at(player)->rect()).adjusted(0, -12, 0, 12);
            cards.append({single ? art_.face(catalog_.card(session_.players().at(player).hand.at(index)))
                                 : art_.back(session_.mode() != GameMode::Bandido),
                          deckRect(), target, 700 + (player * 3 + index) * 150, 650, single, -8,
                          single ? handCards_.at(index)->angle() : 0.0});
            if (single)
                hidden.append(index);
        }
    }
    runMotion(std::move(cards), hidden, 700);
}

void MainWindow::revealMotion(QRectF source) {
    QVector<CardFlight> cards;
    QVector<int> hidden;
    for (int index = 0; index < session_.currentPlayer().hand.size(); ++index) {
        hidden.append(index);
        cards.append({art_.face(catalog_.card(session_.currentPlayer().hand.at(index))), source,
                      handRect(index), index * 120, 550, true, -5, handCards_.at(index)->angle()});
    }
    runMotion(std::move(cards), hidden);
}
} // namespace bandido

namespace bandido {
void MainWindow::returnHome() {
    cancelMotion();
    autosave();
    changeScene(0, [this] { victoryEffect_->cancel(); });
}
void MainWindow::changeScene(int index, std::function<void()> completed) {
    sceneSlide_->cancel();
    if (pages_->currentIndex() == index) {
        if (completed)
            completed();
        return;
    }
    const auto from = pages_->currentWidget()->grab();
    if (index == 0)
        victoryEffect_->cancel();
    pages_->setCurrentIndex(index);
    pages_->currentWidget()->layout()->activate();
    positionTableObjects();
    if (index == 1)
        boardView_->fitBoard();
    const auto to = pages_->currentWidget()->grab();
    if (reducedMotion_ || !isVisible()) {
        if (completed)
            completed();
        return;
    }
    animationBusy_ = true;
    for (auto *card : handCards_)
        card->setEnabled(false);
    sceneSlide_->play(from, to, index == 0, [this, completed = std::move(completed)] {
        animationBusy_ = false;
        if (completed)
            completed();
    });
}
void MainWindow::presentOutcome() {
    if (!session_.started() || session_.outcome() == Outcome::Playing ||
        presentedOutcomeTurn_ == session_.turn())
        return;
    presentedOutcomeTurn_ = session_.turn();
    if (session_.outcome() == Outcome::Lost) {
        showResultChoices();
        return;
    }
    animationBusy_ = true;
    boardView_->setInputEnabled(false);
    boardView_->focusStarter();
    victoryEffect_->play(
        session_.mode() == GameMode::Bandido || session_.mode() == GameMode::Capture,
        [this] { return boardView_->placementRect(session_.board().placements().first(), gamePage_); },
        reducedMotion_);
}
void MainWindow::showResultChoices() {
    animationBusy_ = false;
    outcome_->setText(session_.outcome() == Outcome::Won
                          ? (session_.mode() == GameMode::Escape || session_.mode() == GameMode::Lovers
                                 ? QStringLiteral("自由啦！")
                                 : QStringLiteral("逮到啦！一起赢了！"))
                          : QStringLiteral("差一点点！"));
    resultPanel_->show();
    againButton_->setEnabled(true);
    homeButton_->setEnabled(true);
    positionTableObjects();
    if (!reducedMotion_) {
        const QPoint target = resultPanel_->pos();
        auto *motion = new QPropertyAnimation(resultPanel_, "pos", resultPanel_);
        motion->setDuration(280);
        motion->setEasingCurve(QEasingCurve::OutCubic);
        motion->setStartValue(target + QPoint(0, 45));
        motion->setEndValue(target);
        motion->start(QAbstractAnimation::DeleteWhenStopped);
    }
}
} // namespace bandido
