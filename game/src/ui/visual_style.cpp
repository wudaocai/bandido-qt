#include "visual_style.h"
#include <QPainterPath>
#include <cmath>

namespace bandido {
void drawOutlaw(QPainter &p, QRectF rect, bool bandida) {
    p.save();
    p.translate(rect.topLeft());
    p.scale(rect.width() / 100, rect.height() / 100);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#35231f"));
    if (bandida) {
        p.drawEllipse(QRectF(65, 33, 25, 45));
        p.drawEllipse(QRectF(9, 33, 25, 45));
    }
    p.setBrush(QColor("#f7e7c3"));
    p.drawEllipse(QRectF(27, 16, 46, 50));
    p.setBrush(QColor("#35231f"));
    p.drawRoundedRect(QRectF(24, 32, 52, 22), 11, 11);
    p.setBrush(QColor("#f7e7c3"));
    p.drawEllipse(QRectF(34, 39, 9, 5));
    p.drawEllipse(QRectF(57, 39, 9, 5));
    p.setBrush(QColor(bandida ? "#c44c34" : "#35231f"));
    p.drawChord(QRectF(25, 1, 50, 48), 0, 180 * 16);
    p.drawRoundedRect(QRectF(23, 21, 54, 12), 3, 3);
    p.setPen(QPen(QColor("#f4b44f"), 2));
    for (int x = 29; x < 75; x += 6)
        p.drawLine(x, 24, x, 30);
    p.setPen(QPen(QColor("#35231f"), 3, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(QRectF(43, 50, 14, 9), 180 * 16, 180 * 16);
    QPainterPath shirt;
    shirt.moveTo(30, 65);
    shirt.lineTo(70, 65);
    shirt.lineTo(85, 91);
    shirt.lineTo(15, 91);
    shirt.closeSubpath();
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#f7e7c3"));
    p.drawPath(shirt);
    p.save();
    p.setClipPath(shirt);
    p.setPen(QPen(QColor("#35231f"), 4));
    for (int y = 68; y < 93; y += 8)
        p.drawLine(12, y, 88, y);
    p.restore();
    p.restore();
}
void drawStrata(QPainter &p, QRectF rect) {
    p.save();
    p.setClipRect(rect);
    p.fillRect(rect, QColor("#ce683e"));
    p.setPen(Qt::NoPen);
    const qreal scale = rect.height() / 360;
    for (int row = 0; row < 8; ++row) {
        QPainterPath band;
        const qreal y = rect.top() + (row * 51 + 15) * scale;
        band.moveTo(rect.left() - 20, y);
        for (int x = -20; x <= rect.width() + 20; x += 20)
            band.lineTo(rect.left() + x, y + std::sin(x / (80 * scale) + row * 1.7) * 10 * scale);
        for (int x = rect.width() + 20; x >= -20; x -= 20)
            band.lineTo(rect.left() + x,
                        y + 19 * scale + std::sin(x / (80 * scale) + row * 1.7 + 0.35) * 10 * scale);
        band.closeSubpath();
        p.setBrush(QColor(row % 2 ? "#8a3c2b" : "#a9482d"));
        p.drawPath(band);
    }
    p.setBrush(QColor(53, 35, 31, 75));
    for (int i = 0; i < 95; ++i)
        p.drawEllipse(QPointF(rect.left() + ((i * 137) % 720) * rect.width() / 720,
                              rect.top() + ((i * 83) % 360) * scale),
                      1.4 * scale, 1.4 * scale);
    p.restore();
}
QIcon gameIcon(TableIcon icon, int variant) {
    QPixmap image(96, 96);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#3b2420"), 6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(QColor("#efad4c"));
    switch (icon) {
    case TableIcon::Mask:
        drawOutlaw(p, QRectF(5, 3, 86, 90), variant != 0);
        break;
    case TableIcon::People:
        for (int n = 0; n < qMax(1, variant); ++n) {
            const int x = variant == 1 ? 48 : 18 + n * 60 / qMax(1, variant - 1);
            p.drawEllipse(QPointF(x, 32), 11, 11);
            p.drawRoundedRect(QRectF(x - 12, 50, 24, 26), 9, 9);
        }
        break;
    case TableIcon::Exits:
        p.drawRoundedRect(QRectF(12, 19, 72, 58), 7, 7);
        p.setBrush(QColor("#3b2420"));
        for (int n = 0; n < (variant == 6 ? 6 : 5); ++n)
            p.drawEllipse(QPointF(23 + n % 3 * 25, 31 + n / 3 * 33), 5, 5);
        break;
    case TableIcon::Help:
        p.drawEllipse(QRectF(13, 13, 70, 70));
        p.setFont(QFont("Arial", 40, QFont::Bold));
        p.drawText(image.rect(), Qt::AlignCenter, "?");
        break;
    case TableIcon::Settings:
        p.drawEllipse(QRectF(27, 27, 42, 42));
        for (int n = 0; n < 8; ++n) {
            p.save();
            p.translate(48, 48);
            p.rotate(n * 45);
            p.drawLine(0, -35, 0, -27);
            p.restore();
        }
        p.setBrush(QColor("#f6e8ca"));
        p.drawEllipse(QRectF(39, 39, 18, 18));
        break;
    case TableIcon::Folder:
        p.drawRoundedRect(QRectF(14, 28, 68, 48), 5, 5);
        p.drawLine(16, 27, 16, 20);
        p.drawLine(16, 20, 43, 20);
        break;
    case TableIcon::Save:
        p.drawRoundedRect(QRectF(18, 14, 60, 68), 5, 5);
        p.setBrush(QColor("#f6e8ca"));
        p.drawRect(QRectF(31, 14, 34, 23));
        p.drawRect(QRectF(29, 54, 38, 27));
        break;
    case TableIcon::Menu:
        for (int y : {27, 48, 69})
            p.drawLine(21, y, 75, y);
        break;
    case TableIcon::Left:
    case TableIcon::Right:
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(18, 23, 60, 60), 15 * 16, 255 * 16);
        p.drawLine(icon == TableIcon::Left ? 19 : 77, 23, icon == TableIcon::Left ? 17 : 79, 44);
        p.drawLine(icon == TableIcon::Left ? 19 : 77, 23, icon == TableIcon::Left ? 38 : 58, 23);
        break;
    case TableIcon::Check:
        p.drawLine(20, 48, 40, 68);
        p.drawLine(40, 68, 77, 27);
        break;
    case TableIcon::Cancel:
        p.drawLine(26, 26, 70, 70);
        p.drawLine(26, 70, 70, 26);
        break;
    case TableIcon::Backpack:
        p.drawRoundedRect(QRectF(25, 22, 46, 60), 13, 13);
        p.drawArc(QRectF(35, 10, 26, 24), 0, 180 * 16);
        p.drawRoundedRect(QRectF(33, 53, 30, 20), 5, 5);
        break;
    case TableIcon::Dynamite:
        p.setBrush(QColor("#c96037"));
        p.drawRoundedRect(QRectF(25, 30, 42, 49), 5, 5);
        p.drawLine(48, 30, 58, 14);
        p.drawLine(68, 10, 79, 4);
        p.drawLine(74, 21, 87, 24);
        break;
    case TableIcon::Tool:
        p.drawLine(26, 76, 64, 30);
        p.drawArc(QRectF(47, 10, 31, 32), 110 * 16, 270 * 16);
        break;
    case TableIcon::Map:
        p.drawPolygon(QPolygonF{QPointF(13, 27), QPointF(34, 18), QPointF(62, 29), QPointF(84, 18),
                                QPointF(84, 70), QPointF(62, 81), QPointF(34, 69), QPointF(13, 78)});
        p.drawLine(34, 18, 34, 69);
        p.drawLine(62, 29, 62, 81);
        break;
    case TableIcon::Bottle:
        p.setBrush(QColor("#739c8b"));
        p.drawRoundedRect(QRectF(30, 27, 36, 55), 10, 10);
        p.drawRect(QRectF(38, 13, 20, 15));
        p.drawLine(33, 50, 63, 50);
        break;
    case TableIcon::Alarm:
        p.setBrush(QColor("#c96037"));
        p.drawRoundedRect(QRectF(24, 24, 48, 48), 18, 18);
        p.drawLine(13, 15, 22, 24);
        p.drawLine(74, 24, 84, 14);
        p.drawLine(48, 4, 48, 14);
        p.drawLine(20, 81, 76, 81);
        break;
    case TableIcon::Ladder:
        p.drawLine(28, 12, 28, 84);
        p.drawLine(68, 12, 68, 84);
        for (int y = 22; y < 84; y += 18)
            p.drawLine(28, y, 68, y);
        break;
    case TableIcon::Heart: {
        QPainterPath heart;
        heart.moveTo(48, 80);
        heart.cubicTo(5, 50, 10, 12, 35, 21);
        heart.quadTo(48, 25, 48, 35);
        heart.cubicTo(62, 4, 91, 22, 80, 46);
        heart.quadTo(65, 68, 48, 80);
        p.setBrush(QColor("#c96037"));
        p.drawPath(heart);
        break;
    }
    }
    return QIcon(image);
}
} // namespace bandido
