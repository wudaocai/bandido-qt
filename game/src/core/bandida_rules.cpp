#include "bandida_rules.h"
#include <cassert>

namespace bandido {
QString modeTitle(GameMode mode) {
    if (mode == GameMode::Bandido)
        return QStringLiteral("班迪多");
    return bandidaModes().at(static_cast<int>(mode) - 1).title;
}
const std::array<BandidaModeInfo, 3> &bandidaModes() {
    static const std::array<BandidaModeInfo, 3> modes{
        {{BandidaMode::Capture, QStringLiteral("抓住班迪妲"),
          QStringLiteral("封住所有出口。此模式移除梯子牌。"), 69},
         {BandidaMode::Escape, QStringLiteral("帮助班迪妲逃脱"),
          QStringLiteral("放好梯子，让班迪妲通向梯子，再封住其他出口。"), 70},
         {BandidaMode::Lovers, QStringLiteral("恋人大逃亡"),
          QStringLiteral("接通两人的地道，让他们通向梯子，再封住其他出口。"), 71}}};
    return modes;
}

GoalResult evaluateBandidaGoal(BandidaMode mode, const BandidaGoal &goal) {
    assert(goal.ordinaryExits >= 0);
    const bool closed = goal.ordinaryExits == 0;
    if (mode == BandidaMode::Capture && closed)
        return GoalResult::Won;
    const bool escapeReady = goal.ladderPlaced && goal.ladderReachable;
    const bool loversReady = escapeReady && goal.bandidoPlaced && goal.prisonersConnected;
    if (closed &&
        ((mode == BandidaMode::Escape && escapeReady) || (mode == BandidaMode::Lovers && loversReady)))
        return GoalResult::Won;
    if (closed || goal.drawPileEmpty)
        return GoalResult::Lost;
    return GoalResult::Playing;
}
} // namespace bandido
