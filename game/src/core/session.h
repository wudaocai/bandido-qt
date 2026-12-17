#pragma once
#include "board.h"
#include "bandida_rules.h"
#include <QJsonArray>
#include <QJsonObject>

namespace bandido {

struct Player {
    QString name;
    QVector<int> hand;
    bool brokenTool = false;
};

enum class Outcome { Playing, Won, Lost };
enum class TurnPhase { Ready, MapRemoval, AlarmPlacement, AlarmDiscard };

class Session {
  public:
    explicit Session(const Catalog &catalog);
    void start(const QStringList &names, int difficulty, quint32 seed, GameMode mode = GameMode::Bandido);
    bool play(int handIndex, Cell origin, int rotation, QString *error = nullptr, int side = 6);
    bool exchange(QString *error = nullptr);
    bool removeCards(const QVector<int> &ids, QString *error = nullptr, QVector<int> *disconnected = nullptr);
    bool discardHand(int index, QString *error = nullptr);
    QVector<int> removableCards() const;
    GameMode mode() const { return mode_; }
    TurnPhase phase() const { return phase_; }
    int forcedCard() const { return forcedCard_; }
    int mapCount() const { return mapCount_; }
    bool silentRound() const { return silentOwner_ >= 0; }
    const QVector<int> &discarded() const { return discarded_; }
    QString actionPrompt() const;
    bool handHasMove() const;
    bool started() const { return !players_.isEmpty(); }
    const Board &board() const { return board_; }
    const QVector<Player> &players() const { return players_; }
    const Player &currentPlayer() const { return players_.at(currentPlayer_); }
    int currentPlayerIndex() const { return currentPlayer_; }
    int deckSize() const { return deck_.size(); }
    int turn() const { return turn_; }
    quint32 seed() const { return seed_; }
    Outcome outcome() const { return outcome_; }
    const QString &outcomeReason() const { return outcomeReason_; }
    const QJsonArray &history() const { return history_; }
    int elapsedSeconds() const { return elapsedSeconds_; }
    void addPlaySecond() {
        if (started() && outcome_ == Outcome::Playing)
            ++elapsedSeconds_;
    }
    QJsonObject toJson(bool includeHistory = true) const;
    bool restore(const QJsonObject &json, QString *error = nullptr, bool withHistory = true);

  private:
    void draw(Player &player, int count);
    void nextPlayer();
    void assess();
    void record(const QString &label);
    bool readState(const QJsonObject &json, QString *error);
    bool readBandidaState(const QJsonObject &json, QString *error);
    bool playBandida(int handIndex, Cell origin, int rotation, int side, QString *error);
    void finishBandidaAction();
    void resumeDraw();
    void finishBandidaTurn();
    void assessBandida();
    void discardDeckAlarm();
    void advanceDiscard();
    QVector<int> modeCards() const;
    bool mapRemovalPossible(int count) const;
    const Catalog *catalog_;
    Board board_;
    QVector<Player> players_;
    QVector<int> deck_;
    int currentPlayer_ = 0;
    int turn_ = 1;
    quint32 seed_ = 0;
    Outcome outcome_ = Outcome::Playing;
    QString outcomeReason_;
    int elapsedSeconds_ = 0;
    QJsonArray history_;
    GameMode mode_ = GameMode::Bandido;
    TurnPhase phase_ = TurnPhase::Ready;
    QVector<int> discarded_;
    int turnOwner_ = 0;
    int pendingRefill_ = 0, drawRemaining_ = 0, extraPlays_ = 0;
    int forcedCard_ = -1, mapCount_ = 0, silentOwner_ = -1;
    int discardCursor_ = 0, exchangePasses_ = 0;
    bool exchangeDraw_ = false;
};

} // namespace bandido
