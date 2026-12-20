#pragma once

#include "core/rival.hpp"

#include <variant>

namespace codex {

enum class EndReason { ScoreTarget, EmptyDecks, Stalemate };

// Public events omit private choices and face-down draw identities.
struct GameStarted { std::size_t first; RuleConfig rules; };
struct StarterPlaced { std::size_t seat; CardId card; CardSide side; };
struct ObjectivesRevealed { std::vector<ObjectiveId> objectives; };
struct SecretObjectiveChosen { std::size_t seat; };
struct CardPlaced { std::size_t seat; CardId card; CardSide side; Coord where; };
struct CornerCovered { std::size_t seat; Coord tile; std::size_t corner; };
struct ResourceChanged { std::size_t seat; ResourceBag before; ResourceBag after; };
struct PointsEarned { std::size_t seat; int points; };
struct CardDrawn { std::size_t seat; DrawSource source; };
struct PlayerRested { std::size_t seat; };
struct RivalMoved { RivalMove move; };
struct TurnChanged { std::size_t seat; int round; };
struct EndTriggered { EndReason reason; };
struct FinalRoundStarted { int round; };
struct GameFinished { EndReason reason; std::vector<std::size_t> winners; };

using GameEvent = std::variant<GameStarted, StarterPlaced, ObjectivesRevealed, SecretObjectiveChosen,
                               CardPlaced, CornerCovered, ResourceChanged, PointsEarned, CardDrawn,
                               PlayerRested, RivalMoved, TurnChanged, EndTriggered, FinalRoundStarted,
                               GameFinished>;

}  // namespace codex
