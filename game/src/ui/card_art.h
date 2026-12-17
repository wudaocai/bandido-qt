#pragma once
#include "core/catalog.h"
#include <QImage>
#include <QPixmap>
#include <QHash>

namespace bandido {
QString cardToolTip(const CardDefinition &card);

class CardArt {
  public:
    CardArt();
    QPixmap face(const CardDefinition &card, int rotation = 0) const;
    QPixmap back(bool bandida = false) const;
    const QImage &image(const QString &name) const;

  private:
    QImage load(const QString &relativePath) const;
    QHash<QString, QImage> images_;
    mutable QHash<QString, QPixmap> faces_;
};
} // namespace bandido
