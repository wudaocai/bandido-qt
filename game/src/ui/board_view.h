#pragma once
#include "core/board.h"
#include "card_art.h"
#include <QGraphicsView>
#include <QGraphicsPixmapItem>
#include <QVariantAnimation>
#include <QTimer>

namespace bandido {
class BoardView : public QGraphicsView {
    Q_OBJECT
  public:
    static constexpr int CellPixels = 24;
    explicit BoardView(const CardArt &art, QWidget *parent = nullptr);
    void showBoard(const Board *board);
    void selectCard(int instanceId, int rotation, int side = 6);
    void focusStarter();
    void highlightCards(const QVector<int> &ids, const QVector<int> &disconnected = {});
    void cancelPreview();
    void setLocked(bool locked) { locked_ = locked; }
    void fitBoard();
    void setGridVisible(bool visible) {
        gridVisible_ = visible;
        viewport()->update();
    }
    void movePreview(Cell origin);
    void setInputEnabled(bool enabled);
    void setReducedMotion(bool reduced);
    void trackPointer(QPoint point);
    void setInteractiveDrag(bool dragging) {
        if (dragging) {
            camera_.stop();
            hasPointer_ = false;
        }
        interactiveDrag_ = dragging;
        if (ghost_)
            ghost_->setOpacity(dragging ? 0 : 0.85);
    }
    QRectF previewBodyRect(QWidget *target) const {
        return cardBodyRect({selectedId_, origin_, rotation_, side_}, target);
    }
    void choosePreview() {
        edgeDelay_.stop();
        camera_.stop();
        locked_ = true;
        emit positionPicked(origin_.x, origin_.y);
    }
    void setLastPlacementVisible(bool visible);
    QRectF placementRect(const Placement &placement, QWidget *target) const;
    QRectF cardBodyRect(const Placement &placement, QWidget *target) const;
  signals:
    void previewChanged(int x, int y, const QString &error);
    void positionPicked(int x, int y);
    void placementConfirmed();
    void rotateRequested();
    void cardPicked(int instanceId);
    void previewCameraMoved();

  protected:
    void resizeEvent(QResizeEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void drawBackground(QPainter *painter, const QRectF &rect) override;

  private:
    Cell snap(QPointF point) const;
    void updateAt(QPoint point);
    void moveCamera(qreal scale, QPointF center, bool immediate = false);
    void keepPreviewVisible();
    const CardArt *art_;
    const Board *board_ = nullptr;
    QGraphicsScene scene_;
    QGraphicsPixmapItem *ghost_ = nullptr;
    QGraphicsRectItem *outline_ = nullptr;
    QGraphicsPixmapItem *lastPlacement_ = nullptr;
    QVariantAnimation previewMove_, previewTurn_;
    QVariantAnimation camera_;
    QTimer edgeDelay_;
    QPointF cameraFrom_, cameraTo_;
    qreal scaleFrom_ = 1, scaleTo_ = 1;
    QPointF moveFrom_, moveTo_;
    qreal angleFrom_ = 0, angleTo_ = 0;
    bool interactiveDrag_ = false;
    int selectedId_ = -1;
    int rotation_ = 0;
    int side_ = 6;
    Cell origin_;
    bool locked_ = false;
    bool gridVisible_ = false;
    bool inputEnabled_ = true;
    bool reducedMotion_ = false;
    bool hasPointer_ = false;
    QPoint pointer_;
    bool panning_ = false;
    QPoint panPoint_;
};
} // namespace bandido
