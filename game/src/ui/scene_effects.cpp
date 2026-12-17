#include "scene_effects.h"
#include <QPainter>
#include <QPainterPath>
#include <cmath>

namespace bandido {
SceneSlide::SceneSlide(QWidget *parent) : QWidget(parent) {
    setObjectName("sceneSlide");
    animation_.setDuration(520);
    animation_.setEasingCurve(QEasingCurve::InOutCubic);
    connect(&animation_, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        progress_ = v.toReal();
        update();
    });
    connect(&animation_, &QVariantAnimation::finished, this, &SceneSlide::finish);
    hide();
}
void SceneSlide::play(QPixmap from, QPixmap to, bool home, std::function<void()> completed) {
    animation_.stop();
    from_ = std::move(from);
    to_ = std::move(to);
    home_ = home;
    completed_ = std::move(completed);
    setGeometry(parentWidget()->rect());
    progress_ = 0;
    show();
    raise();
    animation_.setStartValue(0.0);
    animation_.setEndValue(1.0);
    animation_.start();
}
void SceneSlide::finish() {
    animation_.stop();
    hide();
    auto completed = std::move(completed_);
    if (completed)
        completed();
}
void SceneSlide::cancel() {
    animation_.stop();
    completed_ = {};
    hide();
}
void SceneSlide::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.drawPixmap(rect(), from_);
    p.fillRect(rect(), QColor(59, 36, 32, qRound(45 * progress_)));
    const int y = qRound((home_ ? -1 : 1) * height() * (1 - progress_));
    p.fillRect(QRect(0, y, width(), height()), QColor("#f5e7ca"));
    p.drawPixmap(QRect(0, y, width(), height()), to_);
}

VictoryEffect::VictoryEffect(QWidget *parent) : QWidget(parent) {
    setObjectName("victoryEffect");
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    animation_.setDuration(1450);
    connect(&animation_, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        progress_ = v.toReal();
        update();
    });
    connect(&animation_, &QVariantAnimation::finished, this, &VictoryEffect::finish);
    hide();
}
void VictoryEffect::play(bool capture, std::function<QRectF()> target, bool immediate) {
    animation_.stop();
    capture_ = capture;
    target_ = std::move(target);
    progress_ = 0;
    setGeometry(parentWidget()->rect());
    show();
    raise();
    if (immediate) {
        finish();
        return;
    }
    animation_.setStartValue(0.0);
    animation_.setEndValue(1.0);
    animation_.start();
}
void VictoryEffect::cancel() {
    animation_.stop();
    hide();
    target_ = {};
}
void VictoryEffect::finish() {
    animation_.stop();
    progress_ = 1;
    update();
    emit finished();
}
void VictoryEffect::paintEvent(QPaintEvent *) {
    if (!target_)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const auto target = target_();
    const qreal t =
        QEasingCurve(QEasingCurve::OutCubic).valueForProgress(qBound(0.0, (progress_ - .42) / .42, 1.0));
    if (t <= 0)
        return;
    if (!capture_) {
        p.setPen(QPen(QColor("#e5a12f"), 3));
        for (int i = 0; i < 12; ++i) {
            const qreal a = i * 3.14159265 / 6;
            const auto c = target.center() + QPointF(std::cos(a) * (target.width() * .65 + 20),
                                                     std::sin(a) * (target.height() * .8 + 20));
            p.drawLine(c, c + QPointF(std::cos(a) * 16 * t, std::sin(a) * 16 * t));
        }
        return;
    }
    auto chain = [&](QPointF from, QPointF to) {
        const auto direction = to - from;
        const qreal angle = std::atan2(direction.y(), direction.x()) * 180 / 3.14159265;
        const qreal length = std::hypot(direction.x(), direction.y());
        p.save();
        p.translate(from + QPointF((1 - t) * width() * (direction.y() > 0 ? -1 : 1), 0));
        p.rotate(angle);
        for (int i = 0; i <= length / 17; ++i) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor("#4e463b"), 7));
            p.drawEllipse(QRectF(i * 17, -7, (i % 2 ? 24 : 20), (i % 2 ? 10 : 14)));
            p.setPen(QPen(QColor("#c9c0a4"), 3));
            p.drawEllipse(QRectF(i * 17, -7, (i % 2 ? 24 : 20), (i % 2 ? 10 : 14)));
        }
        p.restore();
    };
    chain(target.topLeft() - QPointF(22, 18), target.bottomRight() + QPointF(22, 18));
    chain(target.bottomLeft() + QPointF(-22, 18), target.topRight() + QPointF(22, -18));
    if (progress_ > .82) {
        const qreal drop =
            QEasingCurve(QEasingCurve::OutBack).valueForProgress(qBound(0.0, (progress_ - .82) / .18, 1.0));
        p.translate(target.center() + QPointF(0, -70 * (1 - drop)));
        p.setPen(QPen(QColor("#48392c"), 7));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(-15, -30, 30, 35), 14, 14);
        p.setPen(QPen(QColor("#56382a"), 3));
        p.setBrush(QColor("#ecb64e"));
        p.drawRoundedRect(QRectF(-28, -8, 56, 46), 8, 8);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#56382a"));
        p.drawEllipse(QRectF(-5, 7, 10, 10));
        p.drawRect(QRectF(-3, 14, 6, 10));
    }
}
} // namespace bandido
