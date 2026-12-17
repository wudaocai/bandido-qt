#pragma once
#include <QWidget>
#include <QPixmap>
#include <QVariantAnimation>
#include <functional>

namespace bandido {
struct CardFlight {
    QPixmap face;
    QRectF from;
    QRectF to;
    int delay = 0;
    int duration = 360;
    bool flip = false;
    qreal tilt = 0;
    qreal endTilt = 0;
    bool flipToBack = false;
    int hideAfter = -1;
};

class CardMotion : public QWidget {
    Q_OBJECT
  public:
    explicit CardMotion(QWidget *parent);
    void play(QVector<CardFlight> cards, const QPixmap &back, QRectF shuffle, int shuffleDuration,
              std::function<void()> completed);
    void finish();
    void cancel();
    bool busy() const { return animation_.state() == QAbstractAnimation::Running; }
    void beginDrag(QPixmap face, QRectF body, qreal angle);
    void moveDrag(QRectF body, bool immediate = false);
    void rotateDrag(int quarterTurns, bool immediate = false);
    void endDrag();
    bool dragging() const { return dragging_; }
    QRectF dragRect() const { return dragRect_; }
    qreal dragAngle() const { return dragAngle_; }

  protected:
    void paintEvent(QPaintEvent *) override;

  private:
    void complete();
    QVariantAnimation animation_;
    QVariantAnimation dragMove_, dragTurn_;
    bool dragging_ = false;
    QPixmap dragFace_;
    QRectF dragRect_, dragFrom_, dragTo_;
    qreal dragAngle_ = 0, angleFrom_ = 0, angleTo_ = 0;
    QVector<CardFlight> cards_;
    QPixmap back_;
    QRectF shuffle_;
    int shuffleDuration_ = 0;
    qreal time_ = 0;
    std::function<void()> completed_;
};
} // namespace bandido
