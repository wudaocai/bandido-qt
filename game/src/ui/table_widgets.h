#pragma once
#include <QToolButton>
#include <QPropertyAnimation>

class QLabel;
class QPushButton;

namespace bandido {
class HandCard : public QToolButton {
    Q_OBJECT
    Q_PROPERTY(qreal lift READ lift WRITE setLift)
    Q_PROPERTY(qreal angle READ angle WRITE setAngle)
  public:
    explicit HandCard(int index, QWidget *parent = nullptr);
    int index() const { return index_; }
    qreal lift() const { return lift_; }
    void setLift(qreal value) {
        lift_ = value;
        updateMask();
        update();
    }
    void setReducedMotion(bool reduced);
    qreal angle() const { return angle_; }
    void setAngle(qreal angle) {
        angle_ = angle;
        updateMask();
        update();
    }
    void setCardFace(const QPixmap &face, int rotation, bool animate = false);
    void setFanAngle(qreal angle) { fanAngle_ = angle; }
    void cancelDrag();
    void setFaceVisible(bool visible) {
        faceVisible_ = visible;
        update();
    }
    QRect faceRect() const;
    QRectF bodyRect() const;
  signals:
    void dragStarted(int index, QPoint global);
    void dragMoved(QPoint global);
    void dragFinished(QPoint global);
    void dragRotateRequested();

  protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;

  private:
    void updateMask();
    void hover(qreal value);
    int index_;
    qreal lift_ = 0;
    qreal angle_ = 0, targetAngle_ = 0;
    qreal fanAngle_ = 0;
    QPixmap face_;
    bool dragging_ = false;
    bool reduced_ = false;
    bool faceVisible_ = true;
    QPoint pressedAt_;
    QPropertyAnimation hover_;
    QPropertyAnimation turn_;
};

class DeckWidget : public QWidget {
    Q_OBJECT
  public:
    explicit DeckWidget(QPixmap back, QWidget *parent, bool discarded = false);
    void setBack(QPixmap back) {
        back_ = std::move(back);
        update();
    }
    void setCount(int count) {
        count_ = count;
        update();
    }
    int count() const { return count_; }
    QRect cardRect() const { return QRect(16, 14, 158, 79); }

  protected:
    void paintEvent(QPaintEvent *) override;

  private:
    QPixmap back_;
    int count_ = 0;
    bool discarded_ = false;
};

QLabel *tableLabel(const QString &text, int points = 10, bool bold = false);
QPushButton *tableButton(const QString &text, const QString &name, bool primary = false);
QString tableStyle();
QString gameFontFamily();
} // namespace bandido
