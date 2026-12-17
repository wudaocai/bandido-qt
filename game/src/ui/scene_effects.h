#pragma once
#include <QWidget>
#include <QVariantAnimation>
#include <functional>

namespace bandido {
class SceneSlide : public QWidget {
    Q_OBJECT
  public:
    explicit SceneSlide(QWidget *parent);
    void play(QPixmap from, QPixmap to, bool home, std::function<void()> completed);
    void finish();
    void cancel();
    bool busy() const { return animation_.state() == QAbstractAnimation::Running; }

  protected:
    void paintEvent(QPaintEvent *) override;

  private:
    QPixmap from_, to_;
    QVariantAnimation animation_;
    qreal progress_ = 0;
    bool home_ = true;
    std::function<void()> completed_;
};

class VictoryEffect : public QWidget {
    Q_OBJECT
  public:
    explicit VictoryEffect(QWidget *parent);
    void play(bool capture, std::function<QRectF()> target, bool immediate);
    void cancel();
    void finish();
  signals:
    void finished();

  protected:
    void paintEvent(QPaintEvent *) override;

  private:
    QVariantAnimation animation_;
    std::function<QRectF()> target_;
    qreal progress_ = 0;
    bool capture_ = true;
};
} // namespace bandido
