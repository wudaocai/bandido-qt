#include "main_window.h"
#include "table_widgets.h"
#include "board_view.h"
#include "visual_style.h"
#include "embedded_dialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QApplication>
#include <QTimer>
#include <QLayout>

namespace bandido {
void MainWindow::checkBlockedHand() {
    if (!isVisible() || !session_.started() || pages_->currentIndex() != 1 || !handVisible_ ||
        session_.outcome() != Outcome::Playing || session_.phase() != TurnPhase::Ready ||
        session_.handHasMove())
        return;
    const int turn = session_.turn(), owner = session_.currentPlayerIndex();
    const auto generation = presentationGeneration_;
    QTimer::singleShot(650, this, [this, turn, owner, generation] {
        if (generation != presentationGeneration_ || animationBusy_ || pages_->currentIndex() != 1 ||
            session_.turn() != turn || session_.currentPlayerIndex() != owner || !handVisible_ ||
            session_.phase() != TurnPhase::Ready || session_.outcome() != Outcome::Playing ||
            session_.handHasMove())
            return;
        if (QApplication::activeModalWidget() || EmbeddedDialog::isOpen(this)) {
            checkBlockedHand();
            return;
        }
        exchangeHand();
    });
}
void MainWindow::refreshTurnActions() {
    const bool playing = session_.outcome() == Outcome::Playing;
    const bool map = playing && session_.phase() == TurnPhase::MapRemoval;
    effectButton_->setVisible(map);
    if (map)
        effectButton_->setText(QStringLiteral("移除 %1 张牌").arg(session_.mapCount()));
    effectButton_->setEnabled(!animationBusy_ && mapSelection_.size() == session_.mapCount());
    if (!map)
        mapSelection_.clear();
    boardView_->highlightCards(mapSelection_);
    if (map)
        handPages_->hide();
    if (playing)
        instruction_->setText(session_.actionPrompt());
    const bool canExchange =
        playing && handVisible_ && session_.phase() == TurnPhase::Ready && !session_.handHasMove();
    swapButton_->setVisible(canExchange);
    swapButton_->setEnabled(canExchange && !animationBusy_);
    for (int i = 0; i < session_.currentPlayer().hand.size(); ++i) {
        const bool alarm = session_.phase() == TurnPhase::AlarmPlacement;
        handCards_.at(i)->setEnabled(
            playing && !animationBusy_ && !map &&
            (!alarm || session_.currentPlayer().hand.at(i) == session_.forcedCard()));
    }
    const bool partner =
        selectedIndex_ >= 0 &&
        catalog_.card(session_.currentPlayer().hand.at(selectedIndex_)).effect == CardEffect::Partner;
    partnerButton_->setVisible(partner);
    partnerButton_->setText(QStringLiteral("囚室 %1 出口").arg(partnerSide_));
}

void MainWindow::finishMapSelection() {
    if (animationBusy_)
        return;
    QVector<CardFlight> flights;
    const auto oldHand = session_.currentPlayer().hand;
    const int oldDiscardCount = session_.discarded().size();
    for (const auto &p : session_.board().placements())
        if (mapSelection_.contains(p.instanceId)) {
            const auto from = boardView_->cardBodyRect(p, gamePage_);
            flights.append({art_.face(session_.board().definition(p)), from, discardRect(),
                            static_cast<int>(flights.size()) * 120, 560, false, p.rotation * 90.0, 0});
        }
    QString error;
    QVector<int> disconnected;
    if (!session_.removeCards(mapSelection_, &error, &disconnected)) {
        boardView_->highlightCards(mapSelection_, disconnected);
        instruction_->setText(disconnected.isEmpty()
                                  ? error
                                  : error + QStringLiteral(" 红框为断开区域，牌边相贴不等于隧道相通。"));
        return;
    }
    mapSelection_.clear();
    refreshGame();
    gamePage_->layout()->activate();
    positionTableObjects();
    autosave();
    QVector<int> hidden;
    if (handVisible_ && session_.outcome() == Outcome::Playing) {
        for (int i = 0; i < session_.currentPlayer().hand.size(); ++i)
            if (!oldHand.contains(session_.currentPlayer().hand[i])) {
                hidden.append(i);
                flights.append({art_.face(catalog_.card(session_.currentPlayer().hand[i])), deckRect(),
                                handRect(i), 450, 620, true, -8, handCards_.at(i)->angle()});
            }
    }
    runMotion(std::move(flights), hidden, 0, false, oldDiscardCount);
}

void MainWindow::discardHandCard(int index) {
    const int owner = session_.currentPlayerIndex();
    const int oldDiscardCount = session_.discarded().size();
    const auto oldHand = session_.currentPlayer().hand;
    const auto from = handRect(index);
    const auto face = art_.face(catalog_.card(oldHand.at(index)));
    const qreal angle = handCards_.at(index)->angle();
    QString error;
    if (!session_.discardHand(index, &error)) {
        instruction_->setText(error);
        return;
    }
    refreshGame();
    gamePage_->layout()->activate();
    positionTableObjects();
    autosave();
    QVector<CardFlight> flights{{face, from, discardRect(), 0, 560, false, angle, 0}};
    QVector<int> hidden;
    if (handVisible_ && owner == session_.currentPlayerIndex() && session_.outcome() == Outcome::Playing) {
        for (int i = 0; i < session_.currentPlayer().hand.size(); ++i)
            if (!oldHand.contains(session_.currentPlayer().hand[i])) {
                hidden.append(i);
                flights.append({art_.face(catalog_.card(session_.currentPlayer().hand[i])), deckRect(),
                                handRect(i), 450, 620, true, -8, handCards_.at(i)->angle()});
            }
    }
    runMotion(std::move(flights), hidden, 0, false, oldDiscardCount);
}

EmbeddedDialog *MainWindow::showBandidaRules() {
    const auto mode = pages_->currentIndex() == 1 ? session_.mode() : menuMode_;
    auto *dialog = new EmbeddedDialog(this);
    dialog->setObjectName("bandidaRulesDialog");
    dialog->setWindowTitle(modeTitle(mode));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->resize(760, 680);
    auto *layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(30, 24, 30, 24);
    auto *heading = tableLabel(modeTitle(mode), 26);
    layout->addWidget(heading);
    const auto &info = bandidaModes().at(static_cast<int>(mode) - 1);
    layout->addWidget(tableLabel(info.objective, 15));
    if (mode == GameMode::Lovers) {
        auto *arrival = tableLabel(
            QStringLiteral(
                "开局桌上只有班迪妲。班迪多囚室卡混在牌堆里，抽到后再摆上桌；两人都接到梯子才算逃脱。"),
            13);
        arrival->setObjectName("loversArrivalRule");
        layout->addWidget(arrival);
    }
    layout->addWidget(tableLabel(
        QStringLiteral(
            "连接隧道，每回合出一张、补一张。牌堆用尽前完成目标。换牌后若能出牌，仍可继续当前回合。"),
        12));
    const QStringList captions{QStringLiteral("背包：本回合多补一张"),
                               QStringLiteral("炸药：立即再出一张，最后补牌"),
                               QStringLiteral("损坏工具：暂不补牌，用完后补三张"),
                               QStringLiteral("地图：选择三张牌移除，保持地道连成一片"),
                               QStringLiteral("水瓶：暂停交流，直到该玩家再次出牌"),
                               QStringLiteral("警报：抽到即先摆放，再弃手牌或牌堆"),
                               QStringLiteral("梯子：逃脱终点，保留到合适时机再出")};
    const TableIcon icons[]{TableIcon::Backpack, TableIcon::Dynamite, TableIcon::Tool,  TableIcon::Map,
                            TableIcon::Bottle,   TableIcon::Alarm,    TableIcon::Ladder};
    for (int i = 0; i < captions.size(); ++i) {
        auto *row = new QHBoxLayout;
        auto *icon = new QLabel;
        icon->setPixmap(gameIcon(icons[i]).pixmap(42, 42));
        row->addWidget(icon);
        row->addWidget(tableLabel(captions.at(i), 12), 1);
        layout->addLayout(row);
    }
    auto *button = tableButton(QStringLiteral("准备好了"), "bandidaRulesDone", true);
    connect(button, &QPushButton::clicked, dialog, &QDialog::accept);
    layout->addWidget(button);
    dialog->open();
    return dialog;
}
} // namespace bandido
