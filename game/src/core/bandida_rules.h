#pragma once
#include <QString>
#include <array>

namespace bandido {
enum class BandidaMode { Capture, Escape, Lovers };
enum class GameMode { Bandido, Capture, Escape, Lovers };
QString modeTitle(GameMode mode);
enum class GoalResult { Playing, Won, Lost };
struct BandidaModeInfo {
    BandidaMode mode;
    QString title;
    QString objective;
    int drawPileCards;
};
struct BandidaGoal {
    int ordinaryExits = 3;
    bool ladderPlaced = false;
    bool ladderReachable = false;
    bool bandidoPlaced = false;
    bool prisonersConnected = false;
    bool drawPileEmpty = false;
};
const std::array<BandidaModeInfo, 3> &bandidaModes();
GoalResult evaluateBandidaGoal(BandidaMode mode, const BandidaGoal &goal);
} // namespace bandido
