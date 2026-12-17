#pragma once
#include <QObject>
#include <QPointF>
#include <QTimer>
#include <QElapsedTimer>
#include <functional>

namespace bandido {
class TapBounce : public QObject {
  public:
    explicit TapBounce(QObject *parent, std::function<void()> repaint);
    void tap(bool reduced);
    void start();
    void advance(qreal seconds);
    void reset();
    qreal scale() const { return scale_; }

  private:
    QTimer frames_;
    QElapsedTimer elapsed_;
    qreal scale_ = 1, velocity_ = -.7, seconds_ = 0;
};

struct Tumbleweed {
    QPointF position{-70, 600}, velocity{230, 0};
    qreal angle = 0;
    qreal birthSeconds = .18;
    bool active = false, held = false;
    qreal scale() const {
        const qreal remaining = 1 - qBound(0.0, birthSeconds / .18, 1.0);
        return 1 - remaining * remaining * remaining;
    }
    void launch();
    void step(qreal seconds);
    void toss(QPointF speed);
};
} // namespace bandido
