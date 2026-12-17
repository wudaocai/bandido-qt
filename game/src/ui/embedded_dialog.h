#pragma once
#include <QDialog>
#include <QPointer>
#include <QVariantAnimation>

namespace bandido {
class EmbeddedDialog : public QDialog {
    Q_OBJECT
  public:
    explicit EmbeddedDialog(QWidget *parent);
    ~EmbeddedDialog() override;
    void open();
    static bool isOpen(const QWidget *window);

  protected:
    bool eventFilter(QObject *, QEvent *) override;
    void paintEvent(QPaintEvent *) override;
    void hideEvent(QHideEvent *) override;
    bool focusNextPrevChild(bool next) override;

  private:
    void place(qreal progress = 1);
    QWidget *shade_;
    QPointer<QWidget> previousFocus_;
    QSize preferred_;
    QVariantAnimation entrance_;
};
} // namespace bandido
