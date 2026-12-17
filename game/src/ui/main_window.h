#pragma once
#include "card_art.h"
#include "card_motion.h"
#include "core/session.h"
#include <QMainWindow>

class QStackedWidget;
class QLineEdit;
class QComboBox;
class QSpinBox;
class QLabel;
class QPushButton;

namespace bandido {
class EmbeddedDialog;
class BoardView;
class HandCard;
class DeckWidget;
class SceneSlide;
class VictoryEffect;
class MainWindow : public QMainWindow {
    Q_OBJECT
  public:
    explicit MainWindow(bool automaticSaves = true, QWidget *parent = nullptr);
    const Session &session() const { return session_; }
    void beginGame(const QStringList &names, int difficulty, quint32 seed, GameMode mode = GameMode::Bandido);
    bool saveToPath(const QString &path);
    bool loadFromPath(const QString &path);
    void setReducedMotion(bool reduced);
    bool animationBusy() const { return animationBusy_; }
  signals:
    void presentationFinished();

  protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

  private:
    QWidget *buildMenu();
    EmbeddedDialog *buildSettings();
    QWidget *buildGame();
    void ensureHandCards(int count);

    void startFromMenu();
    void refreshGame(bool handoff = true);
    void refreshHand();
    void updateHandSelection();
    void selectHand(int index);
    void rotate(int delta);
    void cancelSelection();
    void commitPlacement();
    void exchangeHand();
    void revealHand();
    void showRules();
    void returnHome();

    void autosave();

    void changeScene(int index, std::function<void()> completed = {});
    void presentOutcome();
    void showResultChoices();
    void refreshTurnActions();
    EmbeddedDialog *showBandidaRules();
    void checkBlockedHand();
    void discardHandCard(int index);
    void finishMapSelection();

    void openingMotion();
    void revealMotion(QRectF source);
    void runMotion(QVector<CardFlight> cards, const QVector<int> &hiddenHands, int shuffleDuration = 0,
                   bool hideLast = false, int visibleDiscards = -1);
    void refreshDiscardPile(int count = -1);
    void appendDiscardFlights(QVector<CardFlight> &flights, int oldCount);
    void cancelMotion();
    void beginInteractiveDrag(int index, QPoint global);
    void moveInteractiveDrag(QPoint global);
    void endInteractiveDrag(QPoint global, bool commit = true);

    QRectF widgetRect(QWidget *widget, QRect local) const;
    QRectF handRect(int index) const;
    QRectF deckRect() const;
    QRectF discardRect() const;
    void positionTableObjects();

    Catalog catalog_;
    CardArt art_;
    Session session_;
    GameMode menuMode_ = GameMode::Bandido;
    int partnerSide_ = 6;
    int presentedOutcomeTurn_ = -1;
    QVector<int> mapSelection_;

    SceneSlide *sceneSlide_ = nullptr;
    VictoryEffect *victoryEffect_ = nullptr;
    bool automaticSaves_;
    bool handVisible_ = true;
    bool positionChosen_ = false;
    bool previewValid_ = false;
    bool animationBusy_ = false;
    bool reducedMotion_ = false;
    quint64 presentationGeneration_ = 0;
    int selectedIndex_ = -1;
    int rotation_ = 0;
    int draggingIndex_ = -1;
    bool dragEnding_ = false;
    QPoint lastDragPoint_;
    Cell selectedOrigin_;

    QStackedWidget *pages_ = nullptr;
    QWidget *gamePage_ = nullptr;
    QSpinBox *playerCount_ = nullptr;
    QComboBox *difficulty_ = nullptr;
    QVector<QLineEdit *> names_;
    QLineEdit *seedInput_ = nullptr;
    QPushButton *continueButton_ = nullptr;

    QLabel *summary_ = nullptr;
    QLabel *exitsLabel_ = nullptr;
    QLabel *outcome_ = nullptr;
    QLabel *instruction_ = nullptr;
    QLabel *events_ = nullptr;
    QVector<QLabel *> seats_;
    BoardView *boardView_ = nullptr;
    DeckWidget *deckWidget_ = nullptr;
    DeckWidget *discardWidget_ = nullptr;
    CardMotion *motion_ = nullptr;
    QStackedWidget *handPages_ = nullptr;
    QVector<HandCard *> handCards_;
    QWidget *actionStrip_ = nullptr;
    QLabel *handoffLabel_ = nullptr;
    QLabel *handoffBack_ = nullptr;
    QPushButton *confirmButton_ = nullptr;
    QPushButton *swapButton_ = nullptr;
    QPushButton *againButton_ = nullptr;
    QWidget *resultPanel_ = nullptr;
    QPushButton *homeButton_ = nullptr;
    QPushButton *effectButton_ = nullptr;
    QPushButton *partnerButton_ = nullptr;
    EmbeddedDialog *logDialog_ = nullptr;
};
} // namespace bandido
