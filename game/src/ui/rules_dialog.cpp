#include "rules_dialog.h"
#include "table_widgets.h"
#include "core/board.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QPainter>
#include <QTextBrowser>

namespace bandido {
class LessonIllustration : public QWidget {
  public:
    LessonIllustration(const Catalog &catalog, const CardArt &art, QWidget *parent)
        : QWidget(parent), catalog_(&catalog), art_(&art), closed_(&catalog) {
        setMinimumHeight(300);
        closed_.reset(5);
        for (int id : catalog.cardIds()) {
            const auto name = catalog.card(id).id;
            if (name != "straight_closer" && name != "l_corner_closer" && name != "l_corner_closer_reverse")
                continue;
            const auto moves = closed_.legalPlacements(id);
            if (!moves.isEmpty())
                closed_.place(moves.first());
            if (closed_.exits().isEmpty())
                break;
        }
    }
    void setPage(int page) {
        page_ = page;
        update();
    }

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        painter.fillRect(rect(), QColor("#eedebc"));
        painter.translate((width() - 660) / 2.0, (height() - 300) / 2.0);
        auto face = [&](const QString &id, QRect rect, int rotation = 0) {
            painter.drawPixmap(rect, art_->face(catalog_->definition(catalog_->indexOf(id)), rotation));
        };
        painter.setFont(QFont("Microsoft YaHei", 11, QFont::Bold));
        if (page_ == 0) {
            face("start_5", QRect(150, 60, 360, 180));
            painter.setPen(QPen(QColor("#eac47f"), 3));
            for (const QPoint &point :
                 {QPoint(240, 60), QPoint(420, 60), QPoint(240, 240), QPoint(420, 240), QPoint(510, 150)})
                painter.drawEllipse(point, 8, 8);
        } else if (page_ == 1) {
            face("start_5", QRect(66, 45, 264, 132));
            face("straight_h", QRect(330, 45, 264, 132));
            painter.setPen(QColor("#65372b"));
            painter.drawText(QRect(0, 190, 660, 30), Qt::AlignCenter,
                             QStringLiteral("隧道接隧道，土壤接土壤"));
            painter.setPen(QPen(QColor("#ddbf83"), 2));
            painter.drawEllipse(QPoint(330, 111), 12, 12);
            painter.setPen(QColor("#65372b"));
            painter.drawText(QRect(40, 239, 580, 42), Qt::AlignCenter,
                             QStringLiteral("可以旋转或错位；不可重叠，也不能把出口硬堵住。"));
        } else if (page_ == 2) {
            for (int index = 0; index < 3; ++index)
                painter.drawPixmap(QRect(42 + index * 38, 90 + index * 8, 184, 92), art_->back());
            face("long_l_corner", QRect(425, 90, 184, 92));
            painter.setPen(QPen(QColor("#d9b576"), 3));
            painter.drawLine(294, 144, 389, 144);
            painter.drawLine(374, 132, 389, 144);
            painter.drawLine(374, 156, 389, 144);
            painter.setPen(QColor("#65372b"));
            painter.drawText(QRect(20, 219, 290, 40), Qt::AlignCenter, QStringLiteral("每人三张手牌"));
            painter.drawText(QRect(385, 219, 260, 40), Qt::AlignCenter, QStringLiteral("出一张，补一张"));
        } else {
            QRectF bounds;
            for (const auto &card : closed_.placements()) {
                const auto shape = closed_.shape(card);
                bounds |= QRectF(card.origin.x, card.origin.y, shape.width, shape.height);
            }
            const qreal scale = qMin(550 / bounds.width(), 250 / bounds.height());
            painter.translate(330 - bounds.center().x() * scale, 144 - bounds.center().y() * scale);
            painter.scale(scale, scale);
            for (const auto &card : closed_.placements()) {
                const auto &definition = card.instanceId < 0
                                             ? catalog_->definition(catalog_->indexOf("start_5"))
                                             : catalog_->card(card.instanceId);
                const auto shape = closed_.shape(card);
                painter.drawPixmap(QRectF(card.origin.x, card.origin.y, shape.width, shape.height).toRect(),
                                   art_->face(definition, card.rotation));
            }
        }
    }

  private:
    const Catalog *catalog_;
    const CardArt *art_;
    Board closed_;
    int page_ = 0;
};

RulesDialog::RulesDialog(const Catalog &catalog, const CardArt &art, bool starting, QWidget *parent)
    : EmbeddedDialog(parent), starting_(starting) {
    setObjectName("rulesDialog");
    setWindowTitle(QStringLiteral("坐下来，一起围住班迪多"));
    resize(930, 710);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(34, 26, 34, 26);
    layout->setSpacing(14);
    step_ = tableLabel({}, 10);
    step_->setStyleSheet("color:#88513b;");
    layout->addWidget(step_);
    title_ = tableLabel({}, 25, true);
    title_->setObjectName("lessonTitle");
    layout->addWidget(title_);
    illustration_ = new LessonIllustration(catalog, art, this);
    layout->addWidget(illustration_, 1);
    body_ = tableLabel({}, 12);
    body_->setMinimumHeight(74);
    layout->addWidget(body_);
    auto *details = tableButton(QStringLiteral("完整规则"), "fullRulesButton");
    connect(details, &QPushButton::clicked, this, &RulesDialog::showFullRules);
    auto *navigation = new QHBoxLayout;
    navigation->addWidget(details);
    navigation->addStretch();
    previous_ = tableButton(QStringLiteral("上一步"), "lessonPrevious");
    connect(previous_, &QPushButton::clicked, this, [this] { showPage(page_ - 1); });
    navigation->addWidget(previous_);
    next_ = tableButton({}, "lessonNext", true);
    connect(next_, &QPushButton::clicked, this, [this] {
        if (page_ == 3)
            accept();
        else
            showPage(page_ + 1);
    });
    navigation->addWidget(next_);
    layout->addLayout(navigation);
    auto *footer = new QHBoxLayout;
    auto *cancel =
        tableButton(starting ? QStringLiteral("返回开局设置") : QStringLiteral("回到桌面"), "lessonCancel");
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    footer->addWidget(cancel);
    footer->addStretch();
    if (starting) {
        auto *skip = tableButton(QStringLiteral("直接开局"), "skipIntroButton");
        connect(skip, &QPushButton::clicked, this, &QDialog::accept);
        footer->addWidget(skip);
    }
    layout->addLayout(footer);
    showPage(0);
}

void RulesDialog::showPage(int page) {
    static const QStringList titles = {QStringLiteral("围住班迪多"), QStringLiteral("把地道接起来"),
                                       QStringLiteral("每个人，轮流出一张"),
                                       QStringLiteral("封住所有出口，就赢了")};
    static const QStringList descriptions = {
        QStringLiteral("班迪多正在挖地道逃跑。你们站在同一边，一起把所有出口封住。\n5 个出口适合初次游玩，6 "
                       "个出口更有挑战。"),
        QStringLiteral("拖牌到桌面，松手即可出牌。也可以点击手牌，预览落点后按 Enter 确认。\nQ / E / R "
                       "旋转，Esc 取消；所有接触边都必须匹配。"),
        QStringLiteral(
            "出牌后，从牌堆补一张，再轮到下一位。\n可以讨论桌面路线，但请不要展示或描述自己的手牌。"),
        QStringLiteral("用尽头牌或环路封闭出口。牌堆空后，继续打剩余手牌。\n全手牌无处可放才可换牌；所有剩余"
                       "牌均无法摆放且仍有出口时失败。")};
    page_ = qBound(0, page, 3);
    illustration_->setPage(page_);
    step_->setText(QStringLiteral("桌边说明    %1 / 4").arg(page_ + 1));
    title_->setText(titles.at(page_));
    body_->setText(descriptions.at(page_));
    previous_->setEnabled(page_ > 0);
    next_->setText(page_ == 3 ? starting_ ? QStringLiteral("开始游戏") : QStringLiteral("回到桌面")
                              : QStringLiteral("下一步 →"));
}

void RulesDialog::showFullRules() {
    auto *dialog = new EmbeddedDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(QStringLiteral("完整规则与版本说明"));
    dialog->resize(660, 580);
    auto *layout = new QVBoxLayout(dialog);
    auto *text = new QTextBrowser;
    text->setPlainText(QStringLiteral(
        "目标：全体玩家共同封闭所有隧道出口。\n\n"
        "开局：69 张地道牌，1–4 人，每人三张手牌；选择 5 或 6 出口起始面。\n\n"
        "摆放：直角旋转，不可镜像。允许半张牌网格错位，不可重叠；至少连接一处隧道，所有接触边必须匹配。"
        "隧道不能接到土壤，也不能留下连一张纸牌都放不进去的开放空隙。\n\n"
        "回合：摆一张，补一张，再交给下一位。全部封闭立即获胜，胜利后不再补牌。\n\n"
        "换牌：只有当前全部手牌均无合法摆法时才能换牌。按手牌顺序放回牌堆底部，取最多三张，结束回合。\n\n"
        "结束：本版在牌堆耗尽后继续打手牌；所有剩余牌均无法摆放且仍有出口时失败。"
        "不同印次的结束措辞有差异，本项目的选定规则保存在存档中。\n\n"
        "同机合作：不展示、描述自己的手牌。交接时先遮挡手牌，下一位接手后再翻开。\n\n"
        "操作：拖放直接出牌；点击可预览后用 Enter 或确认按钮提交；双击合法落点也可提交。"
        "1/2/3 选牌，Q/E/R 旋转，Esc 取消。滚轮缩放，中键或 Alt+左键平移；右键可旋转预览。"
        "已确认的动作不支持撤销。桌面菜单可减少动效。\n\n"
        "还原边界：使用原创插画；31 类牌型参考公开数据，数量分布为 24×2+7×3=69。"
        "逐张实物核对仍未完成，因此标记为规则验证版。"));
    layout->addWidget(text);
    auto *close = tableButton(QStringLiteral("知道了"), "closeFullRules", true);
    connect(close, &QPushButton::clicked, dialog, &QDialog::accept);
    layout->addWidget(close);
    dialog->open();
}
} // namespace bandido
