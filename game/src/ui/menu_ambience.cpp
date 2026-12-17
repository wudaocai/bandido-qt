#include "menu_ambience.h"
#include "card_art.h"
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QShowEvent>
#include <QHideEvent>
#include <QMouseEvent>
#include <QGraphicsScene>
#include <QGraphicsPixmapItem>
#include <QGraphicsBlurEffect>
#include <cmath>

namespace bandido {
namespace {
qreal randomBetween(qreal low, qreal high) {
    return low + QRandomGenerator::global()->generateDouble() * (high - low);
}
QImage soften(const QImage &source) {
    if (source.isNull())
        return {};
    QGraphicsScene scene;
    auto *item = scene.addPixmap(QPixmap::fromImage(source));
    auto *blur = new QGraphicsBlurEffect;
    blur->setBlurRadius(3);
    item->setGraphicsEffect(blur);
    QImage result(source.size(), QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    QPainter p(&result);
    scene.render(&p, QRectF(result.rect()), QRectF(source.rect()));
    return result;
}
void cloud(QPainter &p, QPointF center, qreal width) {
    p.save();
    p.translate(center);
    p.scale(width / 300, width / 300);
    QPainterPath shape;
    shape.moveTo(-150, 12);
    shape.cubicTo(-130, 1, -95, 10, -72, -6);
    shape.cubicTo(-35, -43, 12, -35, 38, -14);
    shape.cubicTo(78, -27, 89, 0, 126, 2);
    shape.cubicTo(190, 14, 115, 28, -20, 26);
    shape.cubicTo(-85, 33, -165, 23, -150, 12);
    p.fillPath(shape, QColor("#fff0cf"));
    p.restore();
}
const std::array<QRectF, 2> headBounds{QRectF(325, 350, 185, 195), QRectF(167, 650, 195, 190)};
const std::array<QRectF, 2> bodyBounds{QRectF(282, 520, 285, 105), QRectF(150, 720, 290, 174)};
const std::array<QRectF, 4> spriteSources{QRectF(.08, .10, .36, .38), QRectF(.55, .10, .36, .38),
                                          QRectF(.045, .71, .42, .19), QRectF(.53, .57, .42, .33)};
} // namespace

MenuBackdrop::MenuBackdrop(const CardArt &art, QWidget *parent)
    : QWidget(parent), landscape_(soften(art.image("ui/menu_midground_v5.png"))),
      cacti_(art.image("ui/menu_cacti_v5.png")), ground_(art.image("ui/menu_ground_v5.png")),
      characters_(art.image("ui/menu_characters_v5.png")), weedImage_(art.image("ui/tumbleweed_v6.png")),
      heads_{TapBounce(this, [this] { update(); }), TapBounce(this, [this] { update(); })} {
    setObjectName("menuBackdrop");
    setMouseTracking(true);
    frames_.setInterval(33);
    connect(&frames_, &QTimer::timeout, this, [this] {
        const qreal dt = qMin(.05, elapsed_.restart() / 1000.0);
        seconds_ += dt;
        if (!weeds_.first().active && seconds_ >= nextWind_)
            weeds_.first().launch();
        if (heldWeed_ >= 0)
            weeds_[heldWeed_].position = layerTransform(1.15).inverted().map(heldPointer_);
        const bool wasActive = weeds_.first().active;
        for (auto &weed : weeds_)
            weed.step(dt);
        if (wasActive && !weeds_.first().active)
            nextWind_ = seconds_ + randomBetween(10, 22);
        if (heldWeed_ < 0)
            for (int i = weeds_.size() - 1; i > 0; --i)
                if (!weeds_[i].active)
                    weeds_.removeAt(i);
        update();
    });
    camera_.setEasingCurve(QEasingCurve::InOutSine);
    connect(&camera_, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        offset_ = from_ * (1 - v.toReal()) + to_ * v.toReal();
        update();
    });
    connect(&camera_, &QVariantAnimation::finished, this, &MenuBackdrop::drift);
}
void MenuBackdrop::drift() {
    if (reduced_ || !isVisible())
        return;
    from_ = offset_;
    to_ = QPointF((offset_.x() > 0 ? -1 : 1) * randomBetween(18, 28),
                  (offset_.y() > 0 ? -1 : 1) * randomBetween(9, 17));
    camera_.setDuration(qRound(randomBetween(3500, 6000)));
    camera_.setStartValue(0.0);
    camera_.setEndValue(1.0);
    camera_.start();
}
void MenuBackdrop::releaseWeed() {
    if (heldWeed_ < 0)
        return;
    weeds_[heldWeed_].toss({});
    heldWeed_ = -1;
    releaseMouse();
    unsetCursor();
}
bool MenuBackdrop::event(QEvent *event) {
    if (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::UngrabMouse)
        releaseWeed();
    return QWidget::event(event);
}
void MenuBackdrop::setReducedMotion(bool reduced) {
    reduced_ = reduced;
    releaseWeed();
    for (auto &head : heads_)
        head.reset();
    if (reduced) {
        weeds_.resize(1);
        frames_.stop();
        camera_.stop();
        offset_ = {};
        update();
    } else if (isVisible()) {
        elapsed_.start();
        frames_.start();
        drift();
        for (auto &head : heads_)
            head.start();
    }
}
void MenuBackdrop::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    setReducedMotion(reduced_);
}
void MenuBackdrop::hideEvent(QHideEvent *event) {
    releaseWeed();
    weeds_.resize(1);
    frames_.stop();
    camera_.stop();
    for (auto &head : heads_)
        head.reset();
    QWidget::hideEvent(event);
}
QTransform MenuBackdrop::layerTransform(qreal depth) const {
    const qreal scale = qMax(width() / 1672.0, height() / 941.0) * 1.10;
    QTransform transform;
    transform.translate((width() - 1672 * scale) / 2 + offset_.x() * depth,
                        (height() - 941 * scale) / 2 + offset_.y() * depth);
    transform.scale(scale, scale);
    return transform;
}
QRectF MenuBackdrop::headRect(int index) const {
    QRectF bounds = headBounds[index];
    const QSizeF size = bounds.size() * heads_[index].scale();
    bounds = QRectF(bounds.center() - QPointF(size.width() / 2, size.height() / 2), size);
    return layerTransform(1.0).mapRect(bounds);
}
QPointF MenuBackdrop::weedCenter(int index) const {
    return layerTransform(1.15).map(weeds_.at(index).position);
}
void MenuBackdrop::burstWeed(QPointF position) {
    if (reduced_ || weeds_.size() >= 25)
        return;
    Tumbleweed weed;
    weed.launch();
    weed.position = layerTransform(1.15).inverted().map(position);
    const qreal direction = randomBetween(0, 2 * std::acos(-1.0));
    const qreal speed = randomBetween(360, 680);
    weed.velocity = QPointF(std::cos(direction), std::sin(direction)) * speed;
    weed.birthSeconds = 0;
    weeds_.append(weed);
    update();
}
void MenuBackdrop::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        for (int i = weeds_.size() - 1; i >= 0; --i) {
            if (!weeds_[i].active ||
                QLineF(event->position(), weedCenter(i)).length() >= 42 * weeds_[i].scale())
                continue;
            heldWeed_ = i;
            weeds_[i].held = true;
            heldPointer_ = event->position();
            throwSpeed_ = {};
            mouseTime_.start();
            grabMouse();
            setCursor(Qt::ClosedHandCursor);
            event->accept();
            return;
        }
        for (int i = 0; i < 2; ++i)
            if (headRect(i).contains(event->position())) {
                heads_[i].tap(reduced_);
                event->accept();
                return;
            }
    }
    QWidget::mousePressEvent(event);
}
void MenuBackdrop::mouseDoubleClickEvent(QMouseEvent *event) {
    mousePressEvent(event);
}
void MenuBackdrop::mouseMoveEvent(QMouseEvent *event) {
    if (heldWeed_ >= 0) {
        const auto transform = layerTransform(1.15).inverted();
        if (QLineF(event->position(), heldPointer_).length() > .5) {
            const qreal dt = qMax(.008, mouseTime_.restart() / 1000.0);
            throwSpeed_ = (transform.map(event->position()) - transform.map(heldPointer_)) / dt;
        }
        heldPointer_ = event->position();
        weeds_[heldWeed_].position = transform.map(heldPointer_);
        update();
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}
void MenuBackdrop::mouseReleaseEvent(QMouseEvent *event) {
    if (heldWeed_ >= 0 && event->button() == Qt::LeftButton) {
        weeds_[heldWeed_].toss(mouseTime_.elapsed() > 180 ? QPointF{} : throwSpeed_);
        heldWeed_ = -1;
        releaseMouse();
        unsetCursor();
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}
void MenuBackdrop::paintCharacters(QPainter &p) {
    const qreal time = reduced_ ? 0 : seconds_;
    const QTransform source = QTransform::fromScale(characters_.width(), characters_.height());
    for (int i = 0; i < 2; ++i) {
        p.save();
        p.setTransform(layerTransform(1.0));
        p.translate(bodyBounds[i].center());
        p.rotate(std::sin(time * 1.1 + i) * (reduced_ ? 0 : 2.0));
        p.drawImage(QRectF(-bodyBounds[i].width() / 2, -bodyBounds[i].height() / 2, bodyBounds[i].width(),
                           bodyBounds[i].height()),
                    characters_, source.mapRect(spriteSources[i + 2]));
        p.restore();
        p.save();
        p.setTransform(layerTransform(1.0));
        p.translate(headBounds[i].center());
        p.rotate(reduced_ ? 0 : std::sin(time * .9 + i * 2) * 1.8);
        p.scale(heads_[i].scale(), heads_[i].scale());
        p.drawImage(QRectF(-headBounds[i].width() / 2, -headBounds[i].height() / 2, headBounds[i].width(),
                           headBounds[i].height()),
                    characters_, source.mapRect(spriteSources[i]));
        p.restore();
    }
}
void MenuBackdrop::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QLinearGradient sky(0, 0, width(), height() * .6);
    sky.setColorAt(0, QColor("#ffae31"));
    sky.setColorAt(.58, QColor("#ffd48a"));
    sky.setColorAt(1, QColor("#f9e7c5"));
    p.fillRect(rect(), sky);
    p.save();
    p.setTransform(layerTransform(.15));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#ffa434"));
    p.drawEllipse(QRectF(482, 315, 285, 285));
    p.restore();
    const qreal time = reduced_ ? 0 : seconds_;
    for (int i = 0; i < 3; ++i) {
        const qreal phase = time / (10.0 + i * 4) + i * 2.1;
        p.setOpacity(reduced_ ? .7 : .25 + .55 * (.5 + .5 * std::cos(phase * .8)));
        cloud(p,
              QPointF(width() * (std::fmod(.32 + i * .30 + time / (42.0 + i * 9), 1.5) - .25),
                      height() * (.13 + (i % 2) * .16)) +
                  offset_ * .25,
              width() * (.25 + i * .04));
    }
    p.setOpacity(1);
    for (const auto &layer :
         {std::make_pair(&landscape_, .4), std::make_pair(&ground_, 1.1), std::make_pair(&cacti_, .85)}) {
        p.save();
        p.setTransform(layerTransform(layer.second));
        const QRectF target = layer.first == &cacti_    ? QRectF(-20, 30, 1672 * .72, 941 * .72)
                              : layer.first == &ground_ ? QRectF(0, 48, 1672, 941)
                                                        : QRectF(0, 0, 1672, 941);
        p.drawImage(target, *layer.first);
        p.restore();
    }
    paintCharacters(p);
    for (const auto &weed : weeds_) {
        if (!weed.active)
            continue;
        p.save();
        p.setTransform(layerTransform(1.15));
        p.translate(weed.position);
        p.rotate(weed.angle);
        p.scale(weed.scale(), weed.scale());
        p.setOpacity(
            weed.held
                ? 1
                : qBound(0.0, qMin((weed.position.x() + 70) / 100, (1760 - weed.position.x()) / 100), 1.0));
        p.drawImage(QRectF(-48, -48, 96, 96), weedImage_);
        p.restore();
    }
}

PlayfulTitle::PlayfulTitle(QWidget *parent)
    : QWidget(parent), title_(":/bandido/ui/title_v4.png"), bounce_(this, [this] { update(); }) {
    setObjectName("menuTitle");
    setMaximumWidth(640);
    setFixedHeight(300);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setAccessibleName("BANDIDO & BANDIDA");
    setCursor(Qt::PointingHandCursor);
    motion_.setEasingCurve(QEasingCurve::InOutSine);
    connect(&motion_, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        const qreal t = v.toReal();
        offset_ = from_ * (1 - t) + to_ * t;
        scale_ = scaleFrom_ * (1 - t) + scaleTo_ * t;
        tilt_ = tiltFrom_ * (1 - t) + tiltTo_ * t;
        update();
    });
    connect(&motion_, &QVariantAnimation::finished, this, &PlayfulTitle::wander);
}
void PlayfulTitle::wander() {
    if (reduced_ || !isVisible())
        return;
    from_ = offset_;
    scaleFrom_ = scale_;
    tiltFrom_ = tilt_;
    to_ = QPointF(randomBetween(-20, 20), randomBetween(-13, 13));
    scaleTo_ = randomBetween(.88, 1.13);
    tiltTo_ = randomBetween(-8, 8);
    motion_.setDuration(qRound(randomBetween(360, 780)));
    motion_.setStartValue(0.0);
    motion_.setEndValue(1.0);
    motion_.start();
}
void PlayfulTitle::setReducedMotion(bool reduced) {
    reduced_ = reduced;
    bounce_.reset();
    if (reduced) {
        motion_.stop();
        offset_ = {};
        scale_ = 1;
        tilt_ = 0;
        update();
    } else {
        bounce_.start();
        wander();
    }
}
void PlayfulTitle::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    if (!reduced_)
        bounce_.start();
    wander();
}
void PlayfulTitle::hideEvent(QHideEvent *event) {
    motion_.stop();
    bounce_.reset();
    QWidget::hideEvent(event);
}
void PlayfulTitle::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        bounce_.tap(reduced_);
        emit clicked(event->globalPosition().toPoint());
        event->accept();
    } else
        QWidget::mousePressEvent(event);
}
void PlayfulTitle::mouseDoubleClickEvent(QMouseEvent *event) {
    mousePressEvent(event);
}
void PlayfulTitle::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.translate(QPointF(width() / 2.0, height() / 2.0) + offset_);
    p.rotate(tilt_);
    const qreal scale = qMin(1.35, scale_ * bounce_.scale());
    p.scale(scale, scale);
    const auto size =
        title_.size().scaled(QSize(qMax(1, qRound(width() * .62)), height() - 90), Qt::KeepAspectRatio);
    p.drawPixmap(QRect(-size.width() / 2, -size.height() / 2, size.width(), size.height()), title_);
}
} // namespace bandido
