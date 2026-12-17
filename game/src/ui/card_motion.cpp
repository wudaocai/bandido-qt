#include "card_motion.h"
#include <QPainter>
#include <QEasingCurve>
#include <cmath>

namespace bandido {
namespace {
void paper(QPainter &painter, const QPixmap &image, QRectF rect, qreal angle, qreal flip = 1) {
    painter.save();
    painter.translate(rect.center());
    painter.rotate(angle);
    painter.scale(flip, 1);
    const QRectF body(-rect.width() / 2, -rect.height() / 2, rect.width(), rect.height());
    painter.setPen(Qt::NoPen);
    for (int spread = 8; spread > 0; spread -= 2) {
        painter.setBrush(QColor(0, 0, 0, 13));
        painter.drawRoundedRect(body.adjusted(-spread, -spread + 5, spread, spread + 5), 5, 5);
    }
    painter.setBrush(QColor("#e8c58b"));
    painter.drawRoundedRect(body.adjusted(-2, -2, 2, 2), 4, 4);
    painter.drawPixmap(body.toRect(), image);
    painter.restore();
}
} // namespace

CardMotion::CardMotion(QWidget *parent) : QWidget(parent) {
    setObjectName("cardMotion");
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    connect(&animation_, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        time_ = value.toReal();
        update();
    });
    connect(&animation_, &QVariantAnimation::finished, this, &CardMotion::complete);
    dragMove_.setDuration(110);
    dragMove_.setEasingCurve(QEasingCurve::OutCubic);
    dragTurn_.setDuration(190);
    dragTurn_.setEasingCurve(QEasingCurve::OutCubic);
    connect(&dragMove_, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        const qreal t = v.toReal();
        const auto center = dragFrom_.center() * (1 - t) + dragTo_.center() * t;
        const auto size = dragFrom_.size() * (1 - t) + dragTo_.size() * t;
        dragRect_ = QRectF(center - QPointF(size.width() / 2, size.height() / 2), size);
        update();
    });
    connect(&dragTurn_, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        dragAngle_ = angleFrom_ + (angleTo_ - angleFrom_) * v.toReal();
        update();
    });
    hide();
}

void CardMotion::play(QVector<CardFlight> cards, const QPixmap &back, QRectF shuffle, int shuffleDuration,
                      std::function<void()> completed) {
    cancel();
    cards_ = std::move(cards);
    back_ = back;
    shuffle_ = shuffle;
    shuffleDuration_ = shuffleDuration;
    completed_ = std::move(completed);
    int duration = shuffleDuration;
    for (const auto &card : cards_)
        duration = qMax(duration, card.delay + card.duration);
    time_ = 0;
    animation_.setDuration(qMax(duration, 1));
    animation_.setStartValue(0.0);
    animation_.setEndValue(static_cast<qreal>(duration));
    show();
    raise();
    animation_.start();
}

void CardMotion::cancel() {
    endDrag();
    animation_.stop();
    completed_ = {};
    cards_.clear();
    hide();
}

void CardMotion::beginDrag(QPixmap face, QRectF body, qreal angle) {
    cancel();
    dragging_ = true;
    dragFace_ = std::move(face);
    dragRect_ = body;
    dragAngle_ = angle;
    show();
    raise();
    update();
}
void CardMotion::moveDrag(QRectF body, bool immediate) {
    dragMove_.stop();
    dragFrom_ = dragRect_;
    dragTo_ = body;
    if (immediate) {
        dragRect_ = body;
        update();
        return;
    }
    dragMove_.setStartValue(0.0);
    dragMove_.setEndValue(1.0);
    dragMove_.start();
}
void CardMotion::rotateDrag(int quarterTurns, bool immediate) {
    dragTurn_.stop();
    angleFrom_ = dragAngle_;
    angleTo_ = dragAngle_ + std::remainder(quarterTurns * 90.0 - dragAngle_, 360.0);
    if (immediate) {
        dragAngle_ = angleTo_;
        update();
        return;
    }
    dragTurn_.setStartValue(0.0);
    dragTurn_.setEndValue(1.0);
    dragTurn_.start();
}
void CardMotion::endDrag() {
    dragMove_.stop();
    dragTurn_.stop();
    dragging_ = false;
    hide();
}

void CardMotion::complete() {
    auto callback = std::move(completed_);
    animation_.stop();
    cards_.clear();
    hide();
    if (callback)
        callback();
}

void CardMotion::finish() {
    complete();
}

void CardMotion::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    constexpr qreal Pi = 3.141592653589793;
    if (dragging_) {
        paper(painter, dragFace_, dragRect_, dragAngle_);
        return;
    }
    if (time_ < shuffleDuration_ && !shuffle_.isEmpty()) {
        const qreal phase = time_ / shuffleDuration_;
        for (int index = 0; index < 4; ++index) {
            const qreal sway = std::sin(phase * Pi * 6 + index * Pi) * 42 * std::sin(phase * Pi);
            auto rect = shuffle_.translated(sway, -index * 3);
            paper(painter, back_, rect, sway * 0.18);
        }
    }
    const QEasingCurve easing(QEasingCurve::OutCubic);
    for (const auto &card : cards_) {
        if (time_ < card.delay || (card.hideAfter >= 0 && time_ >= card.hideAfter))
            continue;
        const qreal step = qBound(0.0, (time_ - card.delay) / card.duration, 1.0);
        const qreal eased = easing.valueForProgress(step);
        const QPointF center = card.from.center() * (1 - eased) + card.to.center() * eased +
                               QPointF(0, -std::sin(step * Pi) * 48);
        const QSizeF size = card.from.size() * (1 - eased) + card.to.size() * eased;
        const QRectF rect(center - QPointF(size.width() / 2, size.height() / 2), size);
        const qreal turning = qBound(0.0, (step - 0.58) / 0.32, 1.0);
        const qreal flip = card.flip ? qMax(0.035, std::abs(std::cos(turning * Pi))) : 1;
        const bool backVisible = card.flip && (card.flipToBack ? turning >= .5 : turning < .5);
        const QPixmap &image = backVisible ? back_ : card.face;
        paper(painter, image, rect, card.tilt * (1 - eased) + card.endTilt * eased, flip);
    }
}
} // namespace bandido
