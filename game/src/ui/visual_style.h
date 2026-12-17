#pragma once
#include <QIcon>
#include <QPainter>

namespace bandido {
enum class TableIcon {
    Mask,
    People,
    Exits,
    Help,
    Settings,
    Folder,
    Save,
    Menu,
    Left,
    Right,
    Check,
    Cancel,
    Backpack,
    Dynamite,
    Tool,
    Map,
    Bottle,
    Alarm,
    Ladder,
    Heart
};
void drawOutlaw(QPainter &painter, QRectF rect, bool bandida = false);
void drawStrata(QPainter &painter, QRectF rect);
QIcon gameIcon(TableIcon icon, int variant = 0);
} // namespace bandido
