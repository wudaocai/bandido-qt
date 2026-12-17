#pragma once
#include "menu_interactions.h"
#include <QWidget>
#include <QPixmap>
#include <QImage>
#include <QElapsedTimer>
#include <QVariantAnimation>
#include <QVector>
#include <array>

namespace bandido {
class CardArt;
class MenuBackdrop : public QWidget {
    Q_OBJECT
  public:
    explicit MenuBackdrop(const CardArt &art, QWidget *parent = nullptr);
    void setReducedMotion(bool reduced);
    QRectF headRect(int index) const;
    qreal headScale(int index) const { return heads_[index].scale(); }
    QPointF weedCenter(int index = 0) const;
    const Tumbleweed &weed(int index = 0) const { return weeds_.at(index); }
    int weedCount() const { return weeds_.size(); }
    void burstWeed(QPointF position);

  protected:
    bool event(QEvent *) override;
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;

  private:
    void drift();
    void releaseWeed();
    QTransform layerTransform(qreal depth) const;
    void paintCharacters(QPainter &p);
    QImage landscape_, cacti_, ground_, characters_, weedImage_;
    QTimer frames_;
    QElapsedTimer elapsed_, mouseTime_;
    QVariantAnimation camera_;
    QPointF offset_, from_, to_, heldPointer_, throwSpeed_;
    qreal seconds_ = 0, nextWind_ = 4;
    QVector<Tumbleweed> weeds_{Tumbleweed{}};
    int heldWeed_ = -1;
    std::array<TapBounce, 2> heads_;
    bool reduced_ = false;
};

class PlayfulTitle : public QWidget {
    Q_OBJECT
  public:
    explicit PlayfulTitle(QWidget *parent = nullptr);
    void setReducedMotion(bool reduced);
    qreal feedbackScale() const { return bounce_.scale(); }

  signals:
    void clicked(QPoint global);

  protected:
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;

  private:
    void wander();
    QPixmap title_;
    QVariantAnimation motion_;
    TapBounce bounce_;
    QPointF offset_, from_, to_;
    qreal scale_ = 1, scaleFrom_ = 1, scaleTo_ = 1;
    qreal tilt_ = 0, tiltFrom_ = 0, tiltTo_ = 0;
    bool reduced_ = false;
};
} // namespace bandido
