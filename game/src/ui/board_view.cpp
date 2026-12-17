#include "board_view.h"
#include <QMouseEvent>
#include <QWheelEvent>
#include <QScrollBar>
#include <QPainter>
#include <cmath>

namespace bandido {
BoardView::BoardView(const CardArt &art, QWidget *parent) : QGraphicsView(parent), art_(&art) {
    setObjectName("boardView");
    setScene(&scene_);
    setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    setMouseTracking(true);
    setFrameShape(QFrame::NoFrame);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(520, 260);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    previewMove_.setDuration(110);
    previewMove_.setEasingCurve(QEasingCurve::OutCubic);
    previewTurn_.setDuration(190);
    previewTurn_.setEasingCurve(QEasingCurve::OutCubic);
    connect(&previewMove_, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        if (ghost_)
            ghost_->setPos(moveFrom_ * (1 - v.toReal()) + moveTo_ * v.toReal());
    });
    connect(&previewTurn_, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        if (ghost_)
            ghost_->setRotation(angleFrom_ + (angleTo_ - angleFrom_) * v.toReal());
    });
    camera_.setDuration(180);
    camera_.setEasingCurve(QEasingCurve::OutCubic);
    connect(&camera_, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        const qreal t = value.toReal();
        setTransform(
            QTransform::fromScale(scaleFrom_ * (1 - t) + scaleTo_ * t, scaleFrom_ * (1 - t) + scaleTo_ * t));
        centerOn(cameraFrom_ * (1 - t) + cameraTo_ * t);
        if (interactiveDrag_)
            emit previewCameraMoved();
    });
    edgeDelay_.setSingleShot(true);
    edgeDelay_.setInterval(280);
    connect(&edgeDelay_, &QTimer::timeout, this, &BoardView::keepPreviewVisible);
}

void BoardView::showBoard(const Board *board) {
    camera_.stop();
    edgeDelay_.stop();
    previewMove_.stop();
    previewTurn_.stop();
    const auto center = mapToScene(viewport()->rect().center());
    const bool hadBoard = board_ != nullptr;
    board_ = board;
    scene_.clear();
    ghost_ = nullptr;
    outline_ = nullptr;
    lastPlacement_ = nullptr;
    selectedId_ = -1;
    locked_ = false;
    hasPointer_ = false;
    if (!board_)
        return;
    for (const auto &placement : board_->placements()) {
        const auto &definition = board_->definition(placement);
        const auto shape = board_->shape(placement);
        const auto image = art_->face(definition, placement.rotation);
        auto *item = scene_.addPixmap(image);
        item->setTransform(
            QTransform::fromScale(shape.width * CellPixels / static_cast<qreal>(image.width()),
                                  shape.height * CellPixels / static_cast<qreal>(image.height())));
        item->setPos(placement.origin.x * CellPixels, placement.origin.y * CellPixels);
        item->setToolTip(cardToolTip(board_->cardInfo(placement)));
        lastPlacement_ = item;
    }
    for (const auto &exit : board_->exits()) {
        const QPointF point((exit.cell.x + 0.5 + exit.direction.x * 0.5) * CellPixels,
                            (exit.cell.y + 0.5 + exit.direction.y * 0.5) * CellPixels);
        auto *marker = scene_.addEllipse(QRectF(point.x() - 3.5, point.y() - 3.5, 7, 7),
                                         QPen(QColor("#643729"), 1.5), QColor("#f4ae42"));
        marker->setZValue(1);
    }
    scene_.setSceneRect(scene_.itemsBoundingRect().adjusted(-1200, -1200, 1200, 1200));
    if (hadBoard)
        centerOn(center);
}

void BoardView::fitBoard() {
    edgeDelay_.stop();
    hasPointer_ = false;
    camera_.setDuration(180);
    if (!board_)
        return;
    QRectF bounds;
    for (const auto &placement : board_->placements()) {
        const auto shape = board_->shape(placement);
        bounds |= QRectF(placement.origin.x * CellPixels, placement.origin.y * CellPixels,
                         shape.width * CellPixels, shape.height * CellPixels);
    }
    const auto padded = bounds.adjusted(-130, -100, 130, 100);
    const qreal scale =
        qMin((viewport()->width() - 4) / padded.width(), (viewport()->height() - 4) / padded.height());
    moveCamera(scale, padded.center(), board_->placements().size() == 1);
}

void BoardView::moveCamera(qreal scale, QPointF center, bool immediate) {
    camera_.stop();
    scaleFrom_ = transform().m11();
    scaleTo_ = scale;
    cameraFrom_ = mapToScene(viewport()->rect().center());
    cameraTo_ = center;
    if (reducedMotion_ || immediate) {
        setTransform(QTransform::fromScale(scale, scale));
        centerOn(center);
        return;
    }
    camera_.setStartValue(0.0);
    camera_.setEndValue(1.0);
    camera_.start();
}

void BoardView::focusStarter() {
    camera_.setDuration(650);
    moveCamera(qMin(4.0, qMin(viewport()->width() / 260.0, viewport()->height() / 190.0)), QPointF(72, 36));
}

void BoardView::highlightCards(const QVector<int> &ids, const QVector<int> &disconnected) {
    for (auto *item : scene_.items())
        if (item->data(0) == "mapSelection" || item->data(0) == "mapDisconnected") {
            scene_.removeItem(item);
            delete item;
        }
    if (!board_)
        return;
    for (const auto &p : board_->placements())
        if (ids.contains(p.instanceId) || disconnected.contains(p.instanceId)) {
            const auto tile = board_->shape(p);
            const bool isolated = disconnected.contains(p.instanceId);
            const QPen pen(isolated ? QColor("#bd392e") : QColor("#e6b546"), 4,
                           isolated ? Qt::DashLine : Qt::SolidLine);
            auto *outline =
                scene_.addRect(QRectF(p.origin.x * CellPixels, p.origin.y * CellPixels,
                                      tile.width * CellPixels, tile.height * CellPixels),
                               pen, isolated ? QColor(215, 62, 44, 70) : QColor(248, 200, 93, 60));
            outline->setZValue(5);
            outline->setData(0, isolated ? "mapDisconnected" : "mapSelection");
            outline->setData(1, p.instanceId);
            outline->setToolTip(cardToolTip(board_->cardInfo(p)));
        }
}

void BoardView::setLastPlacementVisible(bool visible) {
    if (lastPlacement_)
        lastPlacement_->setVisible(visible);
}

void BoardView::setReducedMotion(bool reduced) {
    reducedMotion_ = reduced;
    if (reduced) {
        edgeDelay_.stop();
        if (camera_.state() == QAbstractAnimation::Running)
            moveCamera(scaleTo_, cameraTo_, true);
        previewMove_.stop();
        previewTurn_.stop();
        if (ghost_) {
            ghost_->setPos(moveTo_);
            ghost_->setRotation(angleTo_);
        }
    }
}

QRectF BoardView::placementRect(const Placement &placement, QWidget *target) const {
    const auto card = board_->shape(placement);
    const QRectF world(placement.origin.x * CellPixels, placement.origin.y * CellPixels,
                       card.width * CellPixels, card.height * CellPixels);
    const auto local = mapFromScene(world).boundingRect();
    return QRectF(viewport()->mapTo(target, local.topLeft()), local.size());
}

QRectF BoardView::cardBodyRect(const Placement &placement, QWidget *target) const {
    const auto bounds = placementRect(placement, target);
    if (placement.rotation % 2 == 0)
        return bounds;
    // 飞牌先绘制横向牌面，再绕中心旋转；不能直接使用旋转后的包围框。
    const QSizeF size(bounds.height(), bounds.width());
    return QRectF(bounds.center() - QPointF(size.width() / 2, size.height() / 2), size);
}

Cell BoardView::snap(QPointF point) const {
    return {static_cast<int>(std::round(point.x() / (3 * CellPixels))) * 3,
            static_cast<int>(std::round(point.y() / (3 * CellPixels))) * 3};
}

void BoardView::selectCard(int instanceId, int rotation, int side) {
    const bool sameCard = instanceId == selectedId_ && side == side_;
    if (!sameCard) {
        hasPointer_ = false;
        previewMove_.stop();
        previewTurn_.stop();
    }
    selectedId_ = instanceId;
    rotation_ = rotation;
    side_ = side;
    if (!sameCard) {
        if (ghost_) {
            scene_.removeItem(ghost_);
            delete ghost_;
            ghost_ = nullptr;
        }
        if (outline_) {
            scene_.removeItem(outline_);
            delete outline_;
            outline_ = nullptr;
        }
    }
    if (instanceId < 0)
        return;
    const Placement selection{instanceId, {}, rotation, side_};
    const auto shape = board_->shape(selection);
    if (!ghost_) {
        ghost_ = scene_.addPixmap(
            art_->face(board_->definition(selection))
                .scaled(6 * CellPixels, 3 * CellPixels, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        ghost_->setZValue(10);
        ghost_->setTransformOriginPoint(ghost_->boundingRect().center());
        ghost_->setRotation(rotation * 90);
        outline_ = scene_.addRect({});
        outline_->setZValue(11);
    }
    ghost_->setOpacity(interactiveDrag_ ? 0 : 0.85);
    outline_->setRect(QRectF(0, 0, shape.width * CellPixels, shape.height * CellPixels));
    previewTurn_.stop();
    angleFrom_ = ghost_->rotation();
    angleTo_ = angleFrom_ + std::remainder(rotation * 90.0 - angleFrom_, 360.0);
    if (sameCard && !reducedMotion_) {
        previewTurn_.setStartValue(0.0);
        previewTurn_.setEndValue(1.0);
        previewTurn_.start();
    } else
        ghost_->setRotation(angleTo_);
    if (hasPointer_)
        updateAt(pointer_);
    else {
        ghost_->hide();
        outline_->hide();
    }
}

void BoardView::cancelPreview() {
    edgeDelay_.stop();
    camera_.stop();
    locked_ = false;
    selectCard(-1, 0);
}

void BoardView::movePreview(Cell origin) {
    origin_ = origin;
    if (!ghost_ || !board_)
        return;
    const bool appeared = ghost_->isVisible();
    const auto shape = board_->shape({selectedId_, origin_, rotation_, side_});
    moveTo_ =
        QPointF((origin.x + shape.width / 2.0) * CellPixels, (origin.y + shape.height / 2.0) * CellPixels) -
        ghost_->boundingRect().center();
    previewMove_.stop();
    moveFrom_ = ghost_->pos();
    if (reducedMotion_ || !appeared)
        ghost_->setPos(moveTo_);
    else {
        previewMove_.setStartValue(0.0);
        previewMove_.setEndValue(1.0);
        previewMove_.start();
    }
    ghost_->show();
    outline_->show();
    outline_->setPos(origin.x * CellPixels, origin.y * CellPixels);
    const QString problem = board_->validate({selectedId_, origin, rotation_, side_});
    outline_->setPen(QPen(problem.isEmpty() ? QColor("#6a8760") : QColor("#b63b29"), 2.2));
    emit previewChanged(origin.x, origin.y, problem);
}

void BoardView::updateAt(QPoint point) {
    pointer_ = point;
    hasPointer_ = true;
    const auto shape = board_->shape({selectedId_, {}, rotation_, side_});
    movePreview(
        snap(mapToScene(point) - QPointF(shape.width * CellPixels / 2.0, shape.height * CellPixels / 2.0)));
    if (!reducedMotion_)
        edgeDelay_.start();
}

void BoardView::trackPointer(QPoint point) {
    if (selectedId_ < 0)
        return;
    if (!viewport()->rect().contains(point)) {
        camera_.stop();
        edgeDelay_.stop();
        return;
    }
    locked_ = false;
    if (!hasPointer_ || point != pointer_) {
        camera_.stop();
        updateAt(point);
    }
}
void BoardView::setInputEnabled(bool enabled) {
    inputEnabled_ = enabled;
    if (!enabled) {
        edgeDelay_.stop();
        camera_.stop();
    }
}
void BoardView::keepPreviewVisible() {
    if (reducedMotion_ || !inputEnabled_ || selectedId_ < 0 || !ghost_ || !ghost_->isVisible() || panning_)
        return;
    const auto shape = board_->shape({selectedId_, origin_, rotation_, side_});
    const QRectF world(origin_.x * CellPixels, origin_.y * CellPixels, shape.width * CellPixels,
                       shape.height * CellPixels);
    const QRectF card = mapFromScene(world).boundingRect();
    QRectF safe = QRectF(viewport()->rect()).adjusted(80, 50, -80, -50);
    QPointF shift;
    if (card.left() < safe.left())
        shift.setX(card.left() - safe.left());
    else if (card.right() > safe.right())
        shift.setX(card.right() - safe.right());
    if (card.top() < safe.top())
        shift.setY(card.top() - safe.top());
    else if (card.bottom() > safe.bottom())
        shift.setY(card.bottom() - safe.bottom());
    if (shift.isNull())
        return;
    shift.setX(qBound(-130.0, shift.x(), 130.0));
    shift.setY(qBound(-100.0, shift.y(), 100.0));
    camera_.setDuration(360);
    moveCamera(transform().m11(), mapToScene(viewport()->rect().center()) + shift / transform().m11());
}

void BoardView::resizeEvent(QResizeEvent *event) {
    edgeDelay_.stop();
    camera_.stop();
    hasPointer_ = false;
    QGraphicsView::resizeEvent(event);
}
void BoardView::mouseMoveEvent(QMouseEvent *event) {
    if (!inputEnabled_) {
        event->accept();
        return;
    }
    if (panning_) {
        edgeDelay_.stop();
        const QPoint delta = event->pos() - panPoint_;
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        panPoint_ = event->pos();
    } else if (selectedId_ >= 0 && !locked_) {
        if (!hasPointer_ || pointer_ != event->pos()) {
            camera_.stop();
            updateAt(event->pos());
        }
    }
    QGraphicsView::mouseMoveEvent(event);
}

void BoardView::mousePressEvent(QMouseEvent *event) {
    if (!inputEnabled_) {
        event->accept();
        return;
    }
    camera_.stop();
    edgeDelay_.stop();
    if (event->button() == Qt::LeftButton && selectedId_ < 0 && board_) {
        const auto point = mapToScene(event->pos());
        for (const auto &p : board_->placements()) {
            const auto tile = board_->shape(p);
            if (QRectF(p.origin.x * CellPixels, p.origin.y * CellPixels, tile.width * CellPixels,
                       tile.height * CellPixels)
                    .contains(point)) {
                emit cardPicked(p.instanceId);
                break;
            }
        }
    }
    if (event->button() == Qt::RightButton && selectedId_ >= 0) {
        emit rotateRequested();
        event->accept();
        return;
    }
    if (event->button() == Qt::MiddleButton ||
        (event->button() == Qt::LeftButton && event->modifiers() & Qt::AltModifier)) {
        camera_.stop();
        panning_ = true;
        hasPointer_ = false;
        panPoint_ = event->pos();
        viewport()->setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && selectedId_ >= 0) {
        if (!hasPointer_ || pointer_ != event->pos())
            updateAt(event->pos());
        locked_ = true;
        emit positionPicked(origin_.x, origin_.y);
        if (!reducedMotion_)
            edgeDelay_.start();
        event->accept();
        return;
    }
    QGraphicsView::mousePressEvent(event);
}

void BoardView::mouseReleaseEvent(QMouseEvent *event) {
    if (panning_) {
        panning_ = false;
        viewport()->unsetCursor();
    }
    QGraphicsView::mouseReleaseEvent(event);
}

void BoardView::leaveEvent(QEvent *event) {
    edgeDelay_.stop();
    if (selectedId_ >= 0)
        camera_.stop();
    QGraphicsView::leaveEvent(event);
}

void BoardView::mouseDoubleClickEvent(QMouseEvent *event) {
    if (inputEnabled_ && event->button() == Qt::LeftButton && selectedId_ >= 0) {
        if (!hasPointer_ || pointer_ != event->pos())
            updateAt(event->pos());
        locked_ = true;
        emit positionPicked(origin_.x, origin_.y);
        emit placementConfirmed();
        event->accept();
        return;
    }
    QGraphicsView::mouseDoubleClickEvent(event);
}

void BoardView::wheelEvent(QWheelEvent *event) {
    edgeDelay_.stop();
    hasPointer_ = false;
    if (!inputEnabled_) {
        event->accept();
        return;
    }
    const qreal factor = event->angleDelta().y() > 0 ? 1.13 : 1 / 1.13;
    const qreal next = qBound(
        0.25, (camera_.state() == QAbstractAnimation::Running ? scaleTo_ : transform().m11()) * factor, 4.0);
    const auto anchor = mapToScene(event->position().toPoint());
    const auto offset = event->position() - QPointF(viewport()->rect().center());
    moveCamera(next, anchor - offset / next);
    event->accept();
}

void BoardView::drawBackground(QPainter *painter, const QRectF &rect) {
    painter->fillRect(rect, QColor("#f7ecd7"));
    if (!gridVisible_)
        return;
    painter->setPen(QPen(QColor(113, 71, 48, 55), 1.4));
    const int step = 3 * CellPixels;
    for (int y = static_cast<int>(std::floor(rect.top() / step)) * step; y < rect.bottom(); y += step)
        for (int x = static_cast<int>(std::floor(rect.left() / step)) * step; x < rect.right(); x += step)
            painter->drawPoint(QPointF(x, y));
}

} // namespace bandido
