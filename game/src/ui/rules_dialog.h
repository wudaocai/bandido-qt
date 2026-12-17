#pragma once
#include "embedded_dialog.h"
#include "core/catalog.h"
#include "card_art.h"

class QLabel;
class QPushButton;

namespace bandido {
class LessonIllustration;
class RulesDialog : public EmbeddedDialog {
    Q_OBJECT
  public:
    RulesDialog(const Catalog &catalog, const CardArt &art, bool starting, QWidget *parent);

  private:
    void showPage(int page);
    void showFullRules();
    int page_ = 0;
    bool starting_;
    QLabel *step_;
    QLabel *title_;
    QLabel *body_;
    QPushButton *next_;
    QPushButton *previous_;
    LessonIllustration *illustration_;
};
} // namespace bandido
