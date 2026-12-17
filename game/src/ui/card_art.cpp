#include "card_art.h"
#include "visual_style.h"
#include <QApplication>
#include <QDir>
#include <QPainterPath>

namespace bandido {
QString cardToolTip(const CardDefinition &card) {
    QString effect;
    switch (card.effect) {
    case CardEffect::Backpack:
        effect = QStringLiteral("本回合结束多补一张牌，之后维持增加后的手牌张数。");
        break;
    case CardEffect::Dynamite:
        effect = QStringLiteral("立即再出一张牌，连出结束后再统一补牌。");
        break;
    case CardEffect::BrokenTool:
        effect = QStringLiteral("暂不补牌；手牌用完后，再补三张。");
        break;
    case CardEffect::Map:
        effect = QStringLiteral("移除指定数量的桌面牌，通常为三张。不能移除囚室或梯子，也不能切断剩余地道。");
        break;
    case CardEffect::Bottle:
        effect = QStringLiteral("暂停玩家间的交流，直到打出此牌的玩家下次出牌。");
        break;
    case CardEffect::AlarmHand:
        effect = QStringLiteral("抽到后立即放置。所有玩家各弃一张手牌，之后按减少后的张数继续。");
        break;
    case CardEffect::AlarmDeck:
        effect = QStringLiteral("抽到后立即放置，弃去牌堆顶的五张牌。梯子和同伴囚室会放回，之后重洗牌堆。");
        break;
    case CardEffect::Ladder:
        effect = QStringLiteral("逃脱终点：将需要逃脱的囚室连到梯子，再封住其余出口。");
        break;
    case CardEffect::Partner:
        effect = QStringLiteral("恋人大逃亡的另一张囚室。将两位大盗与梯子连通，再封住其余出口。");
        break;
    case CardEffect::None:
        return card.name.toHtmlEscaped();
    }
    return QStringLiteral("<table width='260'><tr><td><b>%1</b><br/>%2</td></tr></table>")
        .arg(card.name.toHtmlEscaped(), effect.toHtmlEscaped());
}

CardArt::CardArt() {
    for (const auto &path : {"ui/menu_midground_v5.png", "ui/menu_cacti_v5.png", "ui/menu_ground_v5.png",
                             "ui/menu_characters_v5.png", "ui/tumbleweed_v6.png"})
        images_.insert(QString::fromLatin1(path), load(QString::fromLatin1(path)));
}
QImage CardArt::load(const QString &relativePath) const {
    const auto deployed = QApplication::applicationDirPath() + "/assets";
    const auto directory = QDir(deployed).exists() ? deployed : QString::fromUtf8(BANDIDO_ASSET_DIR);
    return QImage(directory + '/' + relativePath);
}
const QImage &CardArt::image(const QString &name) const {
    static const QImage empty;
    const auto found = images_.constFind(name);
    return found == images_.cend() ? empty : found.value();
}
QPixmap CardArt::face(const CardDefinition &card, int rotation) const {
    const QString key = card.id + ':' + QString::number(rotation);
    if (faces_.contains(key))
        return faces_.value(key);
    constexpr int unit = 120;
    QImage canvas(6 * unit, 3 * unit, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    QPainter p(&canvas);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    drawStrata(p, canvas.rect());
    QPainterPath tunnels;
    const auto &shape = card.shape;
    for (int y = 0; y < shape.height; ++y)
        for (int x = 0; x < shape.width; ++x) {
            if (!shape.path(x, y))
                continue;
            const QPointF center((x + .5) * unit, (y + .5) * unit);
            for (Cell d : {Cell{0, -1}, Cell{1, 0}, Cell{0, 1}, Cell{-1, 0}}) {
                const Cell n = Cell{x, y} + d;
                const bool outside = n.x < 0 || n.y < 0 || n.x >= shape.width || n.y >= shape.height;
                if (!outside && !shape.path(n.x, n.y))
                    continue;
                tunnels.moveTo(center);
                tunnels.lineTo(center + QPointF(d.x, d.y) * (outside ? unit * .5 : unit));
            }
        }
    p.setPen(QPen(QColor("#3b2420"), 86, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(tunnels);
    if (card.endTile)
        for (int y = 1; y < shape.height - 1; ++y)
            for (int x = 1; x < shape.width - 1; ++x) {
                if (!shape.path(x, y))
                    continue;
                int neighbours = 0;
                Cell direction;
                for (Cell d : {Cell{0, -1}, Cell{1, 0}, Cell{0, 1}, Cell{-1, 0}})
                    if (shape.path(x + d.x, y + d.y)) {
                        ++neighbours;
                        direction = d;
                    }
                if (neighbours != 1)
                    continue;
                if (card.effect == CardEffect::Ladder) {
                    const QPointF center((x + .5) * unit, (y + .5) * unit);
                    p.setPen(QPen(QColor("#f2c65f"), 8, Qt::SolidLine, Qt::RoundCap));
                    for (int rail : {-24, 24})
                        p.drawLine(center + QPointF(rail, -39), center + QPointF(rail, 39));
                    for (int rung : {-28, -8, 12, 32})
                        p.drawLine(center + QPointF(-24, rung), center + QPointF(24, rung));
                    continue;
                }
                p.save();
                p.translate((x + .5) * unit, (y + .5) * unit);
                p.rotate(direction.x == 1 ? 0 : direction.x == -1 ? 180 : direction.y == 1 ? 90 : -90);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor("#f8e7c8"));
                p.drawRoundedRect(QRectF(-18, -19, 32, 38), 10, 10);
                p.setPen(QPen(QColor("#3b2420"), 3));
                for (int yy : {-9, 0, 9})
                    p.drawLine(-14, yy, 2, yy);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor("#edb04e"));
                p.drawRoundedRect(QRectF(1, -10, 31, 20), 3, 3);
                p.setBrush(QColor("#fff2c8"));
                p.drawEllipse(QRectF(26, -11, 9, 22));
                p.restore();
            }
    if (card.count == 0 || card.effect == CardEffect::Partner) {
        p.setPen(QPen(QColor("#3b2420"), 12));
        p.setBrush(QColor("#efb34d"));
        p.drawRect(QRectF(211, 62, 298, 236));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#f8e7c8"));
        p.drawRect(QRectF(230, 81, 260, 198));
        drawOutlaw(p, QRectF(264, 84, 192, 193), card.id.contains("bandida"));
        p.setPen(QPen(QColor("#6c392b"), 8));
        for (int x = 247; x < 493; x += 40)
            p.drawLine(x, 80, x, 279);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#3b2420"), 8));
        p.drawRect(QRectF(230, 81, 260, 198));
    }
    if (card.effect != CardEffect::None && card.effect != CardEffect::Partner) {
        const TableIcon icons[]{TableIcon::Mask,  TableIcon::Backpack, TableIcon::Dynamite,
                                TableIcon::Tool,  TableIcon::Map,      TableIcon::Bottle,
                                TableIcon::Alarm, TableIcon::Alarm,    TableIcon::Ladder};
        p.setPen(QPen(QColor("#3b2420"), 4));
        p.setBrush(QColor("#fff0ce"));
        p.drawRoundedRect(QRectF(564, 24, 124, 124), 22, 22);
        p.drawPixmap(QRect(578, 36, 96, 96), gameIcon(icons[static_cast<int>(card.effect)]).pixmap(96, 96));
        if (card.effect == CardEffect::AlarmHand || card.effect == CardEffect::AlarmDeck) {
            p.setFont(QFont("Arial Black", 20));
            p.setPen(QColor("#3b2420"));
            p.drawText(QRect(572, 126, 120, 45), Qt::AlignCenter,
                       card.effect == CardEffect::AlarmHand ? "-1" : "-5");
        }
    }
    p.setPen(QPen(QColor("#793b2b"), 3));
    p.setBrush(Qt::NoBrush);
    p.drawRect(QRectF(1.5, 1.5, 717, 357));
    p.end();
    const auto result = QPixmap::fromImage(canvas).transformed(QTransform().rotate(rotation * 90));
    faces_.insert(key, result);
    return result;
}
QPixmap CardArt::back(bool bandida) const {
    QPixmap result(720, 360);
    result.fill(QColor("#efa940"));
    QPainter p(&result);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#3b2420"), 9));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(18, 18, 684, 324), 25, 25);
    drawOutlaw(p, QRectF(254, 25, 212, 265), bandida);
    p.setPen(QColor("#3b2420"));
    p.setFont(QFont("Arial Black", 29, QFont::Bold));
    p.drawText(QRect(0, 291, 720, 50), Qt::AlignCenter, bandida ? "BANDIDA" : "BANDIDO");
    return result;
}
} // namespace bandido
