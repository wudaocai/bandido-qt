#include "table_widgets.h"
#include <QApplication>
#include <QPainter>
#include <QMouseEvent>
#include <QPushButton>
#include <QLabel>
#include <QPainterPath>
#include <cmath>
#include <QFontDatabase>
#include <QVariantAnimation>
#include <QtWidgets/qdrawutil.h>

static void initializeTableArt() {
    Q_INIT_RESOURCE(table_art);
}

namespace bandido {
HandCard::HandCard(int index, QWidget *parent)
    : QToolButton(parent), index_(index), hover_(this, "lift", this), turn_(this, "angle", this) {
    setObjectName(QString("handCard%1").arg(index));
    setFixedSize(240, 268);
    setIconSize(QSize(232, 116));
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setAccessibleName(QStringLiteral("手牌 %1").arg(index + 1));
    hover_.setDuration(135);
    hover_.setEasingCurve(QEasingCurve::OutCubic);
    turn_.setDuration(190);
    turn_.setEasingCurve(QEasingCurve::OutCubic);
    connect(this, &QToolButton::toggled, this, [this] {
        hover(underMouse() || isChecked() ? 1 : 0);
        if (isChecked())
            raise();
    });
}

QRect HandCard::faceRect() const {
    QTransform transform;
    transform.translate(bodyRect().center().x(), bodyRect().center().y());
    transform.rotate(angle_);
    return transform.mapRect(QRectF(-116, -58, 232, 116)).toAlignedRect();
}

void HandCard::updateMask() {
    QTransform transform;
    transform.translate(bodyRect().center().x(), bodyRect().center().y());
    transform.rotate(angle_);
    setMask(QRegion(transform.map(QPolygonF(QRectF(-122, -64, 244, 128))).toPolygon()));
}

void HandCard::setCardFace(const QPixmap &face, int rotation, bool animate) {
    face_ = face;
    setIcon(QIcon(face.transformed(QTransform().rotate(rotation * 90))));
    turn_.stop();
    targetAngle_ = angle_ + std::remainder(90.0 + fanAngle_ + rotation * 90.0 - angle_, 360.0);
    if (!animate || reduced_) {
        setAngle(targetAngle_);
        return;
    }
    turn_.setStartValue(angle_);
    turn_.setEndValue(targetAngle_);
    turn_.start();
}
QRectF HandCard::bodyRect() const {
    return QRectF(4, 82 - lift_ * 22, 232, 116);
}
void HandCard::setReducedMotion(bool reduced) {
    reduced_ = reduced;
    if (reduced) {
        hover_.stop();
        turn_.stop();
        setLift(underMouse() ? 1 : 0);
        setAngle(targetAngle_);
    }
}
void HandCard::cancelDrag() {
    if (dragging_) {
        dragging_ = false;
        releaseMouse();
        setDown(false);
    }
    setFaceVisible(true);
}

void HandCard::paintEvent(QPaintEvent *) {
    if (!faceVisible_)
        return;
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter.translate(bodyRect().center());
    painter.rotate(angle_);
    const QRect body(-116, -58, 232, 116);
    painter.setPen(Qt::NoPen);
    for (int spread = 8; spread > 0; spread -= 2) {
        painter.setBrush(QColor(0, 0, 0, 19));
        painter.drawRoundedRect(body.adjusted(-spread, -spread + 6, spread, spread + 6), 5, 5);
    }
    painter.setBrush(isChecked() ? QColor("#eda640") : QColor("#f7e8c9"));
    painter.drawRoundedRect(body.adjusted(-3, -3, 3, 3), 4, 4);
    const auto pixmap = face_.isNull() ? icon().pixmap(body.size()) : face_;
    const QSize fitted = pixmap.size().scaled(body.size(), Qt::KeepAspectRatio);
    const QRect target(body.center() - QPoint(fitted.width() / 2, fitted.height() / 2), fitted);
    painter.setBrush(QColor("#34251b"));
    painter.drawRect(body);
    painter.drawPixmap(target, pixmap);
    if (isChecked() || lift_ > 0) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor("#8e442e"), isChecked() ? 2 : 1));
        painter.drawRoundedRect(body.adjusted(-4, -4, 4, 4), 5, 5);
    }
}

void HandCard::hover(qreal value) {
    hover_.stop();
    if (reduced_) {
        setLift(value);
        return;
    }
    hover_.setStartValue(lift_);
    hover_.setEndValue(value);
    hover_.start();
}
void HandCard::enterEvent(QEnterEvent *event) {
    raise();
    hover(1);
    QToolButton::enterEvent(event);
}
void HandCard::leaveEvent(QEvent *event) {
    hover(isChecked() ? 1 : 0);
    QToolButton::leaveEvent(event);
}
void HandCard::mousePressEvent(QMouseEvent *event) {
    if (dragging_ && event->button() == Qt::RightButton) {
        emit dragRotateRequested();
        event->accept();
        return;
    }
    pressedAt_ = event->pos();
    QToolButton::mousePressEvent(event);
}
void HandCard::mouseMoveEvent(QMouseEvent *event) {
    if (!(event->buttons() & Qt::LeftButton) || !isEnabled() ||
        (event->pos() - pressedAt_).manhattanLength() < QApplication::startDragDistance()) {
        QToolButton::mouseMoveEvent(event);
        return;
    }
    if (!dragging_) {
        dragging_ = true;
        grabMouse();
        emit dragStarted(index_, event->globalPosition().toPoint());
    }
    emit dragMoved(event->globalPosition().toPoint());
    event->accept();
}
void HandCard::mouseReleaseEvent(QMouseEvent *event) {
    if (dragging_ && event->button() == Qt::RightButton) {
        event->accept();
        return;
    }
    if (dragging_ && event->button() == Qt::LeftButton) {
        dragging_ = false;
        releaseMouse();
        setDown(false);
        emit dragFinished(event->globalPosition().toPoint());
        event->accept();
        return;
    }
    QToolButton::mouseReleaseEvent(event);
}

DeckWidget::DeckWidget(QPixmap back, QWidget *parent, bool discarded)
    : QWidget(parent), back_(std::move(back)), discarded_(discarded) {
    setObjectName(discarded ? "discardPile" : "deckWidget");
    setFixedSize(190, 148);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    if (discarded)
        setToolTip(QStringLiteral("弃牌堆；换牌先收至这里，再送回抽牌堆底。"));
}
void DeckWidget::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const auto card = cardRect();
    painter.setPen(QPen(QColor("#d5b277"), 1));
    for (int layer = qMin(4, count_) - 1; layer >= 0; --layer) {
        const auto rect = card.translated(-layer * 2, layer * 3);
        painter.fillRect(rect.adjusted(-1, -1, 1, 1), QColor("#c0a477"));
        painter.drawPixmap(rect, back_);
    }
    if (count_ == 0) {
        painter.setPen(QPen(QColor("#627566"), 1, Qt::DashLine));
        painter.drawRoundedRect(card, 4, 4);
    }
    painter.setPen(QColor("#3b2420"));
    painter.setFont(QFont(gameFontFamily(), 14, QFont::Bold));
    painter.drawText(QRect(0, 112, width(), 30), Qt::AlignCenter,
                     discarded_ ? QStringLiteral("弃牌 %1").arg(count_) : QString::number(count_));
}

QLabel *tableLabel(const QString &text, int points, bool bold) {
    auto *result = new QLabel(text);
    result->setFont(QFont(gameFontFamily(), points, bold ? QFont::Bold : QFont::Normal));
    result->setWordWrap(true);
    return result;
}
QString gameFontFamily() {
    static const QString family = [] {
        initializeTableArt();
        const int id = QFontDatabase::addApplicationFont(":/bandido/fonts/ZCOOLKuaiLe-Regular.ttf");
        const auto families = QFontDatabase::applicationFontFamilies(id);
        return families.isEmpty() ? QString("Microsoft YaHei") : families.first();
    }();
    return family;
}

class PaperButton : public QPushButton {
  public:
    explicit PaperButton(const QString &text) : QPushButton(text) {
        setFont(QFont(gameFontFamily(), 15));
        hover_.setDuration(240);
        hover_.setEasingCurve(QEasingCurve::OutBack);
        connect(&hover_, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            lift_ = v.toReal();
            update();
        });
        wobble_.setDuration(700);
        connect(&wobble_, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            const qreal t = v.toReal();
            angle_ = std::sin(t * 4 * 3.141592653589793) * std::pow(1 - t, 2) * 2.4;
            update();
        });
    }

    QSize sizeHint() const override {
        const bool stacked = minimumHeight() >= 88;
        const int iconWidth = icon().isNull() ? 0 : iconSize().width();
        const int labelWidth = fontMetrics().horizontalAdvance(text());
        const int width = stacked ? qMax(iconWidth, labelWidth) + 56
                                  : labelWidth + iconWidth + (iconWidth && labelWidth ? 10 : 0) +
                                        (text().size() == 1 ? 42 : 64);
        return QSize(qMax(76, width), qMax(64, minimumHeight()));
    }
    QSize minimumSizeHint() const override { return sizeHint(); }

  protected:
    void enterEvent(QEnterEvent *e) override {
        animate(1);
        QPushButton::enterEvent(e);
    }
    void leaveEvent(QEvent *e) override {
        animate(0);
        QPushButton::leaveEvent(e);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        if (!isEnabled())
            p.setOpacity(.45);
        const bool reduced = qApp->property("reducedMotion").toBool();
        const qreal lift = reduced ? 0 : lift_;
        p.translate(width() / 2.0, height() / 2.0 - (isDown() ? -1 : lift * 3));
        p.rotate(reduced ? 0 : angle_ * lift);
        p.scale(1 + lift * .075, 1 + lift * .075);
        p.translate(-width() / 2.0, -height() / 2.0);
        const QRectF body = QRectF(rect()).adjusted(7, 7, -7, -7);
        static const QPixmap frame(":/bandido/ui/button_frame_v5.png");
        if (!frame.isNull()) {
            const int rim = width() >= 240 ? 27 : (width() >= 120 ? 23 : 20);
            const int corner = frame.width() / 5;
            qDrawBorderPixmap(&p, body.toRect(), QMargins(rim, rim, rim, rim), frame, frame.rect(),
                              QMargins(corner, corner, corner, corner));
            if (isChecked() || property("primary").toBool()) {
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(245, 180, 69, isChecked() ? 125 : 65));
                p.drawRoundedRect(body.adjusted(8, 6, -8, -7), 8, 8);
            }
        } else {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#b56c3d"));
            p.drawRoundedRect(body.translated(0, 3), 12, 12);
            p.setPen(QPen(QColor("#583426"), isChecked() ? 3 : 2));
            p.setBrush(isChecked() || property("primary").toBool() ? QColor("#f6bb58") : QColor("#fff0ce"));
            p.drawRoundedRect(body, 12, 12);
        }
        if (isChecked()) {
            p.setPen(QPen(QColor("#bf672f"), 2));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(body.adjusted(6, 6, -6, -6), 12, 12);
        }
        if (hasFocus()) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor("#81573a"), 1.5, Qt::DashLine));
            p.drawRoundedRect(body.adjusted(6, 6, -6, -6), 9, 9);
        }
        QRect content = body.toRect().adjusted(14, 6, -14, -6);
        if (!icon().isNull()) {
            const bool stacked = minimumHeight() >= 88 && !text().isEmpty();
            const auto size = iconSize().boundedTo(content.size());
            const int x =
                text().isEmpty() || stacked ? content.center().x() - size.width() / 2 : content.left();
            const int y = stacked ? content.top() : content.center().y() - size.height() / 2;
            p.drawPixmap(QRect(x, y, size.width(), size.height()), icon().pixmap(size));
            if (stacked)
                content.setTop(y + size.height() + 2);
            else if (!text().isEmpty())
                content.setLeft(x + size.width() + 10);
        }
        p.setFont(font());
        p.setPen(QColor("#3b2420"));
        p.drawText(content, Qt::AlignCenter | Qt::TextSingleLine, text());
    }

  private:
    void animate(qreal end) {
        hover_.stop();
        wobble_.stop();
        angle_ = 0;
        if (qApp->property("reducedMotion").toBool()) {
            lift_ = end;
            update();
            return;
        }
        hover_.setStartValue(lift_);
        hover_.setEndValue(end);
        hover_.start();
        if (end && isEnabled()) {
            wobble_.setStartValue(0.0);
            wobble_.setEndValue(1.0);
            wobble_.start();
        }
    }
    QVariantAnimation hover_, wobble_;
    qreal lift_ = 0, angle_ = 0;
};

QPushButton *tableButton(const QString &text, const QString &name, bool primary) {
    auto *result = new PaperButton(text);
    result->setObjectName(name);
    result->setProperty("primary", primary);
    result->setCursor(Qt::PointingHandCursor);
    result->setMinimumHeight(64);
    return result;
}
QString tableStyle() {
    return QStringLiteral(
        "QWidget { color:#3b2420; } QLabel { background:transparent; }"
        "QToolTip { color:#3b2420; background:#fff3d7; border:1px solid #b78c64; "
        "padding:8px; font-size:13px; }"
        "QPushButton { background:#f9efda; border:2px solid #b78c64; border-radius:16px; padding:8px 16px; "
        "}"
        "QPushButton:hover { background:#ffe3ad; border-color:#81492e; } QPushButton:pressed { "
        "background:#efb85e; }"
        "QPushButton:checked { background:#ffd888; border:3px solid #9a5435; }"
        "QPushButton[primary='true'] { background:#efaa41; color:#3b2420; border-color:#8d4e30; "
        "font-weight:bold; }"
        "QPushButton[primary='true']:hover { background:#ffc365; }"
        "QPushButton:disabled { color:#b0a08b; background:#eadfc9; border-color:#cebea4; }"
        "QPushButton:focus { border:3px solid #855333; }"
        "QLineEdit,QComboBox,QSpinBox { background:#fff5de; color:#3b2420; border:2px solid #c0a581; "
        "border-radius:12px; padding:8px; }"
        "QFrame#setupPanel { background:transparent; border:0; "
        "}"
        "QWidget#handTray { background:transparent; border:0; }"
        "QWidget#resultPanel { background:#f3d89e; border:2px solid #b58b5d; border-radius:18px; }"
        "QLabel#statChip { background:#f1c777; border-radius:16px; padding:8px 18px; color:#3b2420; "
        "font-weight:bold; }"
        "QWidget#actionStrip { background:#f0dec0; border:0; border-radius:16px; }"
        "QDialog { background:#f5e7ca; } QCheckBox { spacing:8px; }"
        "QCheckBox::indicator { width:18px; height:18px; border:2px solid #b19774; border-radius:5px; "
        "background:#fff3d7; }"
        "QCheckBox::indicator:checked { background:#dc8c38; border-color:#8e5130; }"
        "QTextBrowser { background:#fff3da; border:1px solid #c1a17a; border-radius:16px; padding:16px; }"
        "QStatusBar { background:#efd6a7; color:#613b29; } QStatusBar::item { border:none; }");
}
} // namespace bandido
