#include "main_window.h"
#include "table_widgets.h"
#include "board_view.h"
#include "visual_style.h"
#include "menu_ambience.h"

#include "storage/save_repository.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QButtonGroup>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QLineEdit>
#include <QSpinBox>
#include <QComboBox>
#include <QStackedWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QRegularExpressionValidator>
#include <QAction>
#include <QCheckBox>
#include "embedded_dialog.h"
#include <QRandomGenerator>

namespace bandido {
QWidget *MainWindow::buildMenu() {
    auto *page = new MenuBackdrop(art_);
    auto *layout = new QHBoxLayout(page);
    layout->setContentsMargins(42, 32, 54, 32);
    layout->setSpacing(32);
    auto *story = new QVBoxLayout;
    auto *title = new PlayfulTitle;
    connect(title, &PlayfulTitle::clicked, page,
            [page](QPoint global) { page->burstWeed(page->mapFromGlobal(global)); });
    story->addWidget(title);
    story->addStretch();
    layout->addLayout(story, 1);
    auto *panel = new QFrame;
    panel->setObjectName("setupPanel");
    panel->setStyleSheet(
        "QFrame#setupPanel { background-color: rgba(255, 241, 209, 205); border-radius: 24px; }");
    panel->setFixedWidth(470);
    panel->setMaximumHeight(720);
    auto *setup = new QVBoxLayout(panel);
    setup->setContentsMargins(8, 8, 8, 8);
    setup->setSpacing(4);
    auto *modes = new QGridLayout;
    modes->setSpacing(6);
    auto *modeGroup = new QButtonGroup(page);
    const QStringList modeNames{QStringLiteral("班迪多"), QStringLiteral("抓住班迪妲"),
                                QStringLiteral("帮助班迪妲逃脱"), QStringLiteral("恋人大逃亡")};
    const QStringList objectNames{"bandidoModeButton", "bandidaModeButton", "escapeModeButton",
                                  "loversModeButton"};
    for (int index = 0; index < 4; ++index) {
        auto *button = tableButton(modeNames.at(index), objectNames.at(index));
        button->setCheckable(true);
        button->setFixedHeight(92);
        button->setFont(QFont(gameFontFamily(), 15));
        button->setIcon(gameIcon(index == 3   ? TableIcon::Heart
                                 : index == 2 ? TableIcon::Ladder
                                              : TableIcon::Mask,
                                 index == 1 ? 1 : 0));
        button->setIconSize({32, 32});
        modeGroup->addButton(button, index);
        modes->addWidget(button, index / 2, index % 2);
    }
    modeGroup->button(0)->setChecked(true);
    connect(modeGroup, &QButtonGroup::idClicked, this,
            [this](int index) { menuMode_ = static_cast<GameMode>(index); });
    setup->addLayout(modes);
    setup->addSpacing(4);
    setup->addWidget(tableLabel(QStringLiteral("同桌人数"), 12, true));
    playerCount_ = new QSpinBox(page);
    playerCount_->setObjectName("playerCount");
    playerCount_->setRange(1, 4);
    playerCount_->hide();
    auto *people = new QHBoxLayout;
    auto *peopleGroup = new QButtonGroup(page);
    for (int count = 1; count <= 4; ++count) {
        auto *button = tableButton(QString::number(count), QString("playersChoice%1").arg(count));
        button->setCheckable(true);
        button->setMinimumHeight(64);
        button->setIcon(gameIcon(TableIcon::People, count));
        button->setIconSize({33, 33});
        button->setToolTip(QStringLiteral("%1 人").arg(count));
        peopleGroup->addButton(button, count);
        people->addWidget(button);
    }
    peopleGroup->button(1)->setChecked(true);
    connect(peopleGroup, &QButtonGroup::idClicked, playerCount_, &QSpinBox::setValue);
    connect(playerCount_, &QSpinBox::valueChanged, this,
            [peopleGroup](int count) { peopleGroup->button(count)->setChecked(true); });
    setup->addLayout(people);
    setup->addWidget(tableLabel(QStringLiteral("起始出口"), 12, true));
    difficulty_ = new QComboBox(page);
    difficulty_->setObjectName("difficulty");
    difficulty_->addItems({"5", "6"});
    difficulty_->hide();
    auto *levels = new QHBoxLayout;
    auto *levelGroup = new QButtonGroup(page);
    for (int value = 5; value <= 6; ++value) {
        auto *button = tableButton(QString::number(value), QString("difficultyChoice%1").arg(value));
        button->setIcon(gameIcon(TableIcon::Exits, value));
        button->setIconSize({46, 46});
        button->setMinimumHeight(64);
        button->setCheckable(true);
        button->setToolTip(value == 5 ? QStringLiteral("轻松围捕") : QStringLiteral("挑战围捕"));
        levelGroup->addButton(button, value - 5);
        levels->addWidget(button);
    }
    levelGroup->button(0)->setChecked(true);
    connect(levelGroup, &QButtonGroup::idClicked, difficulty_, &QComboBox::setCurrentIndex);
    connect(difficulty_, &QComboBox::currentIndexChanged, this,
            [levelGroup](int index) { levelGroup->button(index)->setChecked(true); });
    setup->addLayout(levels);
    setup->addStretch();
    auto *start = tableButton(QStringLiteral("开始冒险"), "startGameButton", true);
    start->setMinimumHeight(72);
    start->setFont(QFont(gameFontFamily(), 19));
    start->setIcon(gameIcon(TableIcon::Check));
    start->setIconSize({27, 27});
    connect(start, &QPushButton::clicked, this, &MainWindow::startFromMenu);
    setup->addWidget(start);
    continueButton_ = tableButton(QStringLiteral("继续冒险"), "continueButton");
    continueButton_->setMinimumHeight(60);
    continueButton_->setEnabled(QFileInfo::exists(SaveRepository::defaultPath()));
    connect(continueButton_, &QPushButton::clicked, this,
            [this] { loadFromPath(SaveRepository::defaultPath()); });
    setup->addWidget(continueButton_);
    auto *settings = buildSettings();
    auto *bottom = new QHBoxLayout;
    bottom->setSpacing(14);
    bottom->addStretch();
    auto *help = tableButton({}, "menuRulesButton");
    help->setFixedSize(80, 68);
    help->setIcon(gameIcon(TableIcon::Help));
    help->setIconSize({30, 30});
    help->setToolTip(QStringLiteral("玩法"));
    help->setAccessibleName(QStringLiteral("玩法"));
    connect(help, &QPushButton::clicked, this, &MainWindow::showRules);
    bottom->addWidget(help);
    auto *load = tableButton({}, "menuLoadButton");
    load->setFixedSize(80, 68);
    load->setIcon(gameIcon(TableIcon::Folder));
    load->setIconSize({30, 30});
    load->setToolTip(QStringLiteral("读取存档"));
    load->setAccessibleName(QStringLiteral("读取存档"));
    connect(load, &QPushButton::clicked, this, [this] {
        const auto path =
            QFileDialog::getOpenFileName(this, QStringLiteral("读取对局"), {}, "Bandido (*.json)");
        if (!path.isEmpty())
            loadFromPath(path);
    });
    bottom->addWidget(load);
    auto *gear = tableButton({}, "menuSettingsButton");
    gear->setFixedSize(80, 68);
    gear->setIcon(gameIcon(TableIcon::Settings));
    gear->setIconSize({30, 30});
    gear->setToolTip(QStringLiteral("设置"));
    gear->setAccessibleName(QStringLiteral("设置"));
    connect(gear, &QPushButton::clicked, settings, &EmbeddedDialog::open);
    bottom->addWidget(gear);
    bottom->addStretch();
    setup->addLayout(bottom);
    layout->addWidget(panel);
    return page;
}

EmbeddedDialog *MainWindow::buildSettings() {
    auto *settings = new EmbeddedDialog(this);
    settings->setObjectName("settingsDialog");
    settings->setWindowTitle(QStringLiteral("桌边设置"));
    settings->resize(530, 580);
    auto *options = new QVBoxLayout(settings);
    options->setContentsMargins(42, 36, 42, 36);
    options->setSpacing(14);
    options->addWidget(tableLabel(QStringLiteral("桌边设置"), 25));
    auto *names = new QFormLayout;
    for (int index = 0; index < 4; ++index) {
        auto *name = new QLineEdit(QStringLiteral("玩家 %1").arg(index + 1));
        name->setObjectName(QString("playerName%1").arg(index));
        name->setMaxLength(24);
        names_.append(name);
        names->addRow(QStringLiteral("玩家 %1").arg(index + 1), name);
    }
    options->addLayout(names);
    auto *advanced = new QCheckBox(QStringLiteral("指定开局种子"));
    advanced->setObjectName("seedOption");
    options->addWidget(advanced);
    seedInput_ = new QLineEdit;
    seedInput_->setObjectName("seedInput");
    seedInput_->setPlaceholderText(QStringLiteral("随机"));
    seedInput_->hide();
    seedInput_->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,10}"), seedInput_));
    options->addWidget(seedInput_);
    connect(advanced, &QCheckBox::toggled, seedInput_, &QWidget::setVisible);
    connect(advanced, &QCheckBox::toggled, this, [this](bool enabled) {
        if (!enabled)
            seedInput_->clear();
    });
    auto *reduced = new QCheckBox(QStringLiteral("减少动效"));
    reduced->setObjectName("reducedMotionCheck");
    connect(reduced, &QCheckBox::toggled, this, &MainWindow::setReducedMotion);
    options->addWidget(reduced);
    auto *done = tableButton(QStringLiteral("完成"), "settingsDone", true);
    connect(done, &QPushButton::clicked, settings, &QDialog::accept);
    options->addWidget(done);
    return settings;
}
} // namespace bandido
