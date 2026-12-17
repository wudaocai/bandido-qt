#include "menu_interactions.h"
#include <cmath>

namespace bandido {
TapBounce::TapBounce(QObject *parent, std::function<void()> repaint) : QObject(parent) {
    frames_.setInterval(16);
    connect(&frames_, &QTimer::timeout, this, [this, repaint] {
        advance(qMin(.05, elapsed_.restart() / 1000.0));
        repaint();
    });
}
void TapBounce::start() {
    elapsed_.start();
    frames_.start();
}
void TapBounce::advance(qreal dt) {
    // Small physics steps keep rebounds stable even when a frame is late.
    dt = qBound(0.0, dt, .05);
    while (dt > 0) {
        const qreal step = qMin(dt, 1.0 / 240);
        seconds_ += step;
        const qreal floor = .95 + .025 * std::sin(seconds_ * 1.3);
        velocity_ -= 3.8 * step;
        scale_ += velocity_ * step;
        if (scale_ < floor) {
            scale_ = floor;
            velocity_ = qMax(.68, -velocity_ * .64);
        }
        if (scale_ > 1.35) {
            scale_ = 1.35;
            velocity_ = -.7;
        }
        dt -= step;
    }
}
void TapBounce::tap(bool reduced) {
    if (reduced)
        return;
    velocity_ = qMin(3.2, qMax(0.0, velocity_) + 1.65);
    if (!frames_.isActive())
        start();
}
void TapBounce::reset() {
    frames_.stop();
    scale_ = 1;
    velocity_ = -.7;
    seconds_ = 0;
}
void Tumbleweed::launch() {
    position = {-70, 600};
    velocity = {230, 0};
    angle = 0;
    birthSeconds = .18;
    active = true;
    held = false;
}
void Tumbleweed::step(qreal dt) {
    if (!active)
        return;
    dt = qBound(0.0, dt, .05);
    birthSeconds = qMin(.18, birthSeconds + dt);
    if (held)
        return;
    velocity.rx() += (230 - velocity.x()) * (1 - std::exp(-1.4 * dt));
    const qreal baseline = 590 + 26 * std::sin(position.x() / 210);
    velocity.ry() += ((baseline - position.y()) * 9 - velocity.y() * 4) * dt;
    position += velocity * dt;
    angle += velocity.x() * dt * 1.7;
    if (position.x() < -70) {
        position.setX(-70);
        velocity.setX(qMax(0.0, velocity.x()));
    }
    position.setY(qBound(80.0, position.y(), 890.0));
    if (position.x() > 1760)
        active = false;
}
void Tumbleweed::toss(QPointF speed) {
    held = false;
    velocity = {qBound(-620.0, speed.x(), 620.0), qBound(-620.0, speed.y(), 620.0)};
}
} // namespace bandido
