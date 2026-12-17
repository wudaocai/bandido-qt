#include "embedded_dialog.h"
#include "table_widgets.h"
#include <QApplication>
#include <QEvent>
#include <QHideEvent>
#include <QPainter>
#include <QtWidgets/qdrawutil.h>

namespace bandido {
namespace {
class PanelShade : public QWidget {
  public:
    using QWidget::QWidget;

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(48, 27, 20, 115));
    }
};
} // namespace
EmbeddedDialog::EmbeddedDialog(QWidget *parent)
    : QDialog(nullptr, Qt::Widget), shade_(new PanelShade(parent->window())) {
    setParent(shade_, Qt::Widget);
    shade_->setObjectName("panelShade");
    shade_->hide();
    shade_->parentWidget()->installEventFilter(this);
    setAttribute(Qt::WA_StyledBackground, false);
    setStyleSheet("bandido--EmbeddedDialog { background:transparent; }");
    entrance_.setDuration(260);
    entrance_.setEasingCurve(QEasingCurve::OutCubic);
    connect(&entrance_, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) { place(v.toReal()); });
}
EmbeddedDialog::~EmbeddedDialog() {
    shade_->deleteLater();
}
bool EmbeddedDialog::isOpen(const QWidget *window) {
    for (auto *panel : window->findChildren<EmbeddedDialog *>())
        if (panel->isVisible())
            return true;
    return false;
}
void EmbeddedDialog::place(qreal progress) {
    const QSize available = shade_->size() - QSize(36, 36);
    const QSize fitted = preferred_.boundedTo(available);
    setGeometry((shade_->width() - fitted.width()) / 2,
                (shade_->height() - fitted.height()) / 2 + qRound((1 - progress) * 45), fitted.width(),
                fitted.height());
}
void EmbeddedDialog::open() {
    if (isVisible()) {
        shade_->raise();
        return;
    }
    previousFocus_ = QApplication::focusWidget();
    preferred_ = size().expandedTo(minimumSizeHint());
    shade_->setGeometry(shade_->parentWidget()->rect());
    shade_->show();
    shade_->raise();
    show();
    setFocus(Qt::PopupFocusReason);
    entrance_.stop();
    if (qApp->property("reducedMotion").toBool()) {
        place();
        return;
    }
    entrance_.setStartValue(0.0);
    entrance_.setEndValue(1.0);
    entrance_.start();
}
bool EmbeddedDialog::eventFilter(QObject *object, QEvent *event) {
    if (object == shade_->parentWidget() && event->type() == QEvent::Resize && isVisible()) {
        shade_->setGeometry(shade_->parentWidget()->rect());
        place();
    }
    return QDialog::eventFilter(object, event);
}
void EmbeddedDialog::hideEvent(QHideEvent *event) {
    entrance_.stop();
    shade_->hide();
    if (previousFocus_ && previousFocus_->isVisible())
        previousFocus_->setFocus(Qt::OtherFocusReason);
    QDialog::hideEvent(event);
}
bool EmbeddedDialog::focusNextPrevChild(bool next) {
    auto *first = QApplication::focusWidget();
    if (!first)
        first = this;
    auto *candidate = first;
    do {
        candidate = next ? candidate->nextInFocusChain() : candidate->previousInFocusChain();
        if (candidate != this && isAncestorOf(candidate) && candidate->isVisible() &&
            candidate->isEnabled() && (candidate->focusPolicy() & Qt::TabFocus)) {
            candidate->setFocus(next ? Qt::TabFocusReason : Qt::BacktabFocusReason);
            break;
        }
    } while (candidate != first);
    return true;
}
void EmbeddedDialog::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    static const QPixmap frame(":/bandido/ui/embedded_panel_v6.png");
    if (frame.isNull()) {
        p.fillRect(rect(), QColor("#fff0ce"));
        p.setPen(QPen(QColor("#6e3926"), 5));
        p.drawRect(rect().adjusted(3, 3, -3, -3));
    } else {
        const int corner = frame.width() / 5;
        qDrawBorderPixmap(&p, rect(), QMargins(42, 42, 42, 42), frame, frame.rect(),
                          QMargins(corner, corner, corner, corner));
    }
}
} // namespace bandido
