#include "main_window.h"
#include "table_widgets.h"
#include "board_view.h"
#include "visual_style.h"
#include "scene_effects.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QFileDialog>
#include <QAction>
#include "embedded_dialog.h"
#include <QRandomGenerator>

namespace bandido {
void MainWindow::ensureHandCards(int count) {
    while (handCards_.size() < count) {
        const int index = handCards_.size();
        auto *card = new HandCard(index, handPages_->widget(0));
        handCards_.append(card);
        connect(card, &QToolButton::clicked, this, [this, index] { selectHand(index); });
        connect(card, &HandCard::dragStarted, this, &MainWindow::beginInteractiveDrag);
        connect(card, &HandCard::dragMoved, this, &MainWindow::moveInteractiveDrag);
        connect(card, &HandCard::dragRotateRequested, this, [this] { rotate(1); });
        connect(card, &HandCard::dragFinished, this, [this](QPoint point) { endInteractiveDrag(point); });
    }
}

QWidget *MainWindow::buildGame() {
    gamePage_ = new QWidget;
    gamePage_->setAutoFillBackground(true);
    auto palette = gamePage_->palette();
    palette.setColor(QPalette::Window, QColor("#f5e7ca"));
    gamePage_->setPalette(palette);
    auto *layout = new QVBoxLayout(gamePage_);
    layout->setContentsMargins(28, 18, 28, 12);
    layout->setSpacing(8);
    auto *top = new QHBoxLayout;
    top->setSpacing(20);
    auto *brand = tableLabel("BANDIDO", 21, true);
    brand->setObjectName("gameBrand");
    brand->setStyleSheet("color:#743e2b;");
    top->addWidget(brand);
    summary_ = tableLabel({}, 12);
    summary_->setObjectName("gameSummary");
    top->addWidget(summary_, 1);
    exitsLabel_ = tableLabel({});
    exitsLabel_->setObjectName("statChip");
    top->addWidget(exitsLabel_);
    auto *rules = tableButton({}, "rulesButton");
    rules->setIcon(gameIcon(TableIcon::Help));
    rules->setToolTip(QStringLiteral("玩法"));
    rules->setAccessibleName(QStringLiteral("玩法"));
    connect(rules, &QPushButton::clicked, this, &MainWindow::showRules);
    top->addWidget(rules);
    auto *save = tableButton({}, "saveButton");
    save->setIcon(gameIcon(TableIcon::Save));
    save->setToolTip(QStringLiteral("保存"));
    save->setAccessibleName(QStringLiteral("保存"));
    connect(save, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getSaveFileName(this, QStringLiteral("保存对局"), "bandido-save.json",
                                                       "Bandido (*.json)");
        if (!path.isEmpty())
            saveToPath(path);
    });
    top->addWidget(save);
    auto *more = tableButton({}, "tableMenuButton");
    more->setIcon(gameIcon(TableIcon::Menu));
    more->setToolTip(QStringLiteral("桌面菜单"));
    more->setAccessibleName(QStringLiteral("桌面菜单"));
    for (auto *button : {rules, save, more}) {
        button->setIconSize({28, 28});
        button->setFixedSize(76, 68);
    }
    auto *menu = new EmbeddedDialog(this);
    menu->setObjectName("tableMenuPanel");
    menu->resize(440, 600);
    auto *menuLayout = new QVBoxLayout(menu);
    menuLayout->setContentsMargins(40, 30, 40, 30);
    menuLayout->setSpacing(8);
    menuLayout->addWidget(tableLabel(QStringLiteral("桌边歇一会"), 24));
    auto command = [&](const QString &text, const QString &name, bool checkable = false) {
        auto *action = new QAction(text, menu);
        action->setObjectName(name);
        action->setCheckable(checkable);
        auto *button = tableButton(text, name + "Button");
        button->setCheckable(checkable);
        menuLayout->addWidget(button);
        connect(button, &QPushButton::clicked, action, &QAction::trigger);
        connect(action, &QAction::toggled, button, &QPushButton::setChecked);
        return action;
    };
    auto *fit = command(QStringLiteral("看全桌面"), "fitTableAction");
    auto *grid = command(QStringLiteral("显示吸附网格"), "gridAction", true);
    auto *reduced = command(QStringLiteral("减少动效"), "reducedMotionAction", true);
    connect(reduced, &QAction::toggled, this, &MainWindow::setReducedMotion);
    auto *log = command(QStringLiteral("最近行动"), "logAction");
    auto *home = command(QStringLiteral("返回初始界面"), "homeAction");
    connect(home, &QAction::triggered, this, [this, menu] {
        menu->accept();
        returnHome();
    });
    connect(fit, &QAction::triggered, menu, &QDialog::accept);
    connect(log, &QAction::triggered, menu, &QDialog::accept);
    auto *done = tableButton(QStringLiteral("继续冒险"), "tableMenuDone", true);
    menuLayout->addWidget(done);
    connect(done, &QPushButton::clicked, menu, &QDialog::accept);
    connect(more, &QPushButton::clicked, this, [this, menu, reduced, fit, grid] {
        reduced->setChecked(reducedMotion_);
        fit->setEnabled(!animationBusy_);
        grid->setEnabled(!animationBusy_);
        menu->findChild<QPushButton *>("fitTableActionButton")->setEnabled(fit->isEnabled());
        menu->findChild<QPushButton *>("gridActionButton")->setEnabled(grid->isEnabled());
        menu->open();
    });
    top->addWidget(more);
    layout->addLayout(top);
    auto *seats = new QHBoxLayout;
    seats->setSpacing(8);
    seats->addStretch();
    for (int index = 0; index < 4; ++index) {
        auto *seat = tableLabel({}, 10);
        seat->setObjectName(QString("seat%1").arg(index));
        seats_.append(seat);
        seats->addWidget(seat);
    }
    seats->addStretch();
    layout->addLayout(seats);
    resultPanel_ = new QWidget(gamePage_);
    resultPanel_->setObjectName("resultPanel");
    auto *result = new QVBoxLayout(resultPanel_);
    result->setContentsMargins(18, 12, 18, 12);
    outcome_ = tableLabel({}, 30);
    outcome_->setObjectName("outcomeLabel");
    outcome_->setAlignment(Qt::AlignCenter);
    result->addWidget(outcome_);
    auto *choices = new QHBoxLayout;
    againButton_ = tableButton(QStringLiteral("再来一局"), "againButton", true);
    homeButton_ = tableButton(QStringLiteral("回到初始界面"), "resultHomeButton");
    for (auto *button : {againButton_, homeButton_}) {
        button->setFixedHeight(82);
        button->setFont(QFont(gameFontFamily(), 22));
        choices->addWidget(button);
    }
    result->addLayout(choices);
    connect(homeButton_, &QPushButton::clicked, this, &MainWindow::returnHome);
    connect(againButton_, &QPushButton::clicked, this, [this] {
        if (animationBusy_ || session_.outcome() == Outcome::Playing)
            return;
        QStringList names;
        for (const auto &player : session_.players())
            names.append(player.name);
        beginGame(names, session_.board().difficulty(), QRandomGenerator::global()->generate(),
                  session_.mode());
    });
    resultPanel_->hide();
    boardView_ = new BoardView(art_);
    layout->addWidget(boardView_, 1);
    connect(fit, &QAction::triggered, boardView_, &BoardView::fitBoard);
    connect(grid, &QAction::toggled, boardView_, &BoardView::setGridVisible);
    auto *actionSpace = new QWidget;
    actionSpace->setFixedHeight(78);
    auto *actionLayout = new QHBoxLayout(actionSpace);
    actionLayout->setContentsMargins(0, 0, 0, 0);
    actionLayout->addStretch();
    actionStrip_ = new QWidget;
    actionStrip_->setObjectName("actionStrip");
    auto *actions = new QHBoxLayout(actionStrip_);
    actions->setContentsMargins(7, 4, 7, 4);
    auto *left = tableButton({}, "rotateLeftButton");
    left->setIcon(gameIcon(TableIcon::Left));
    left->setToolTip(QStringLiteral("逆时针 · Q"));
    left->setAccessibleName(QStringLiteral("逆时针旋转"));
    connect(left, &QPushButton::clicked, this, [this] { rotate(-1); });
    actions->addWidget(left);
    auto *right = tableButton({}, "rotateButton");
    right->setIcon(gameIcon(TableIcon::Right));
    right->setToolTip(QStringLiteral("顺时针 · E / R"));
    right->setAccessibleName(QStringLiteral("顺时针旋转"));
    connect(right, &QPushButton::clicked, this, [this] { rotate(1); });
    actions->addWidget(right);
    confirmButton_ = tableButton(QStringLiteral("出牌"), "confirmButton", true);
    confirmButton_->setMinimumWidth(150);
    confirmButton_->setIcon(gameIcon(TableIcon::Check));
    confirmButton_->setToolTip(QStringLiteral("确认 · Enter"));
    connect(confirmButton_, &QPushButton::clicked, this, &MainWindow::commitPlacement);
    actions->addWidget(confirmButton_);
    auto *cancel = tableButton({}, "cancelButton");
    cancel->setIcon(gameIcon(TableIcon::Cancel));
    cancel->setToolTip(QStringLiteral("放回 · Esc"));
    cancel->setAccessibleName(QStringLiteral("放回手牌"));
    connect(cancel, &QPushButton::clicked, this, &MainWindow::cancelSelection);
    actions->addWidget(cancel);
    for (auto *button : {left, right, confirmButton_, cancel})
        button->setIconSize({26, 26});
    actionLayout->addWidget(actionStrip_);
    actionStrip_->hide();
    effectButton_ = tableButton(QStringLiteral("移除选中的牌"), "mapRemoveButton", true);
    effectButton_->hide();
    connect(effectButton_, &QPushButton::clicked, this, &MainWindow::finishMapSelection);
    actionLayout->addWidget(effectButton_);
    actionLayout->addStretch();
    swapButton_ = tableButton(QStringLiteral("换一手牌"), "exchangeButton", true);
    connect(swapButton_, &QPushButton::clicked, this, &MainWindow::exchangeHand);
    actionLayout->addWidget(swapButton_);
    swapButton_->hide();
    partnerButton_ = tableButton(QStringLiteral("囚室 6 出口"), "partnerSideButton");
    partnerButton_->hide();
    connect(partnerButton_, &QPushButton::clicked, this, [this] {
        partnerSide_ = partnerSide_ == 5 ? 6 : 5;
        if (selectedIndex_ >= 0) {
            boardView_->selectCard(session_.currentPlayer().hand.at(selectedIndex_), rotation_, partnerSide_);
            updateHandSelection();
        }
    });
    actions->addWidget(partnerButton_);
    layout->addWidget(actionSpace);
    auto *tray = new QWidget;
    tray->setObjectName("handTray");
    auto *trayLayout = new QVBoxLayout(tray);
    trayLayout->setContentsMargins(12, 0, 12, 0);
    handPages_ = new QStackedWidget;
    handPages_->setFixedHeight(268);
    auto *hand = new QWidget;
    handPages_->addWidget(hand);
    auto *cover = new QWidget;
    auto *coverLayout = new QHBoxLayout(cover);
    coverLayout->addStretch();
    handoffBack_ = new QLabel;
    handoffBack_->setPixmap(art_.back().scaled(160, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    coverLayout->addWidget(handoffBack_);
    coverLayout->addSpacing(20);
    handoffLabel_ = tableLabel({}, 14, true);
    coverLayout->addWidget(handoffLabel_);
    auto *reveal = tableButton(QStringLiteral("翻牌"), "revealHandButton", true);
    reveal->setMinimumSize(170, 66);
    reveal->setIcon(gameIcon(TableIcon::Mask));
    reveal->setToolTip(QStringLiteral("其他玩家移开视线后，查看自己的手牌"));
    connect(reveal, &QPushButton::clicked, this, &MainWindow::revealHand);
    coverLayout->addSpacing(20);
    coverLayout->addWidget(reveal);
    coverLayout->addStretch();
    handPages_->addWidget(cover);
    trayLayout->addWidget(handPages_);
    layout->addWidget(tray);
    instruction_ = tableLabel({}, 9);
    instruction_->setObjectName("instructionLabel");
    instruction_->setAlignment(Qt::AlignCenter);
    instruction_->setMinimumHeight(20);
    layout->addWidget(instruction_);
    logDialog_ = new EmbeddedDialog(this);
    logDialog_->setWindowTitle(QStringLiteral("最近行动"));
    logDialog_->resize(600, 390);
    auto *logLayout = new QVBoxLayout(logDialog_);
    logLayout->setContentsMargins(40, 32, 40, 32);
    logLayout->addWidget(tableLabel(QStringLiteral("最近行动"), 24));
    events_ = tableLabel({});
    events_->setObjectName("eventLog");
    logLayout->addWidget(events_);
    auto *closeLog = tableButton(QStringLiteral("回到桌边"), "closeLogButton", true);
    logLayout->addWidget(closeLog);
    connect(closeLog, &QPushButton::clicked, logDialog_, &QDialog::accept);
    connect(log, &QAction::triggered, logDialog_, &EmbeddedDialog::open);
    deckWidget_ = new DeckWidget(art_.back(), gamePage_);
    discardWidget_ = new DeckWidget({}, gamePage_, true);
    motion_ = new CardMotion(gamePage_);
    victoryEffect_ = new VictoryEffect(gamePage_);
    connect(victoryEffect_, &VictoryEffect::finished, this, &MainWindow::showResultChoices);
    ensureHandCards(3);
    connect(boardView_, &BoardView::cardPicked, this, [this](int id) {
        if (animationBusy_ || session_.phase() != TurnPhase::MapRemoval ||
            !session_.removableCards().contains(id))
            return;
        if (mapSelection_.contains(id))
            mapSelection_.removeOne(id);
        else if (mapSelection_.size() < session_.mapCount())
            mapSelection_.append(id);
        boardView_->highlightCards(mapSelection_);
        effectButton_->setEnabled(mapSelection_.size() == session_.mapCount());
    });
    connect(boardView_, &BoardView::previewCameraMoved, this, [this] {
        if (draggingIndex_ < 0)
            return;
        motion_->moveDrag(boardView_->previewBodyRect(gamePage_), reducedMotion_);
    });
    connect(boardView_, &BoardView::rotateRequested, this, [this] { rotate(1); });
    connect(boardView_, &BoardView::placementConfirmed, this, &MainWindow::commitPlacement);
    connect(boardView_, &BoardView::previewChanged, this, [this](int x, int y, const QString &error) {
        selectedOrigin_ = {x, y};
        previewValid_ = error.isEmpty();
        instruction_->setText(error);
        instruction_->setStyleSheet("color:#a74730;");
        confirmButton_->setEnabled(!animationBusy_ && positionChosen_ && previewValid_);
    });
    connect(boardView_, &BoardView::positionPicked, this, [this](int x, int y) {
        selectedOrigin_ = {x, y};
        positionChosen_ = true;
        confirmButton_->setEnabled(!animationBusy_ && previewValid_);
        if (previewValid_)
            instruction_->clear();
    });
    return gamePage_;
}
} // namespace bandido
