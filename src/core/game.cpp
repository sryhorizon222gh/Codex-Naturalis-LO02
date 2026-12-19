#include "core/game.hpp"
#include "core/factory.hpp"

#include <algorithm>
#include <cctype>
#include <random>
#include <set>
#include <stdexcept>
#include <string_view>

namespace codex {

int PlayerResult::objectivePoints() const
{
    int points = 0;
    for (const auto& objective : objectives) points += objective.points;
    return points;
}

int PlayerResult::total() const { return immediateScore + objectivePoints(); }

namespace {

void validatePlayers(std::vector<PlayerConfig>& players, std::optional<std::string_view> rivalName, int triggerScore)
{
    const bool solo = rivalName.has_value();
    const auto nonSpace = [](unsigned char c) { return !std::isspace(c); };
    std::string reserved(rivalName.value_or(""));
    reserved.erase(reserved.begin(), std::find_if(reserved.begin(), reserved.end(), nonSpace));
    reserved.erase(std::find_if(reserved.rbegin(), reserved.rend(), nonSpace).base(), reserved.end());
    for (auto& c : reserved) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (players.empty() || players.size() > 4 || solo != (players.size() == 1) || triggerScore < 1) {
        throw std::invalid_argument("Invalid player count, rival or score target.");
    }
    std::set<std::string> names;
    std::set<PawnColor> colors;
    for (auto& player : players) {
        auto& name = player.name;
        name.erase(name.begin(), std::find_if(name.begin(), name.end(), nonSpace));
        name.erase(std::find_if(name.rbegin(), name.rend(), nonSpace).base(), name.end());
        std::string key = name;
        for (auto& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (key.empty() || (solo && !reserved.empty() && key == reserved) || !names.insert(key).second ||
            player.color < PawnColor::Red || player.color > PawnColor::Yellow ||
            !colors.insert(player.color).second) {
            throw std::invalid_argument("Invalid or duplicate player name or color.");
        }
    }
}

}  // namespace

Game::Game(std::vector<PlayerConfig> players, std::uint32_t seed, RuleConfig rules)
    : Game(StandardCardFactory{}.createCatalog(), StandardObjectiveFactory{}.createCatalog(),
           players, std::nullopt,
           players.size() == 1 ? std::make_unique<TyborAI>(rules.rivalDifficulty) : nullptr,
           seed, rules)
{
}

Game::Game(CardCatalog cards, ObjectiveCatalog objectives, std::vector<PlayerConfig> players,
           std::optional<DeckOrder> decks, std::unique_ptr<RivalStrategy> rival,
           std::uint32_t seed, RuleConfig rules)
    : catalog_(std::move(cards)), objectives_(std::move(objectives)), rival_(std::move(rival)),
      market_(catalog_, [&] {
          validatePlayers(players, rival_ ? std::optional<std::string_view>(rival_->name()) : std::nullopt, rules.triggerScore);
          auto order = decks ? std::move(*decks) : shuffledDeckOrder(catalog_, seed);
          // Include cards claimed during rival preparation, even with a partial deck.
          initialPlayable_.insert(order.resource.begin(), order.resource.end());
          initialPlayable_.insert(order.gold.begin(), order.gold.end());
          if (rival_) {
              Market::validate(catalog_, order);
              rival_->prepare(catalog_, order);
          }
          return order;
      }()),
      rules_(rules), objectiveOrder_(objectives_.allIds())
{
    auto starters = catalog_.ids(CardCategory::Starter);
    const auto count = players.size();
    if (starters.size() < count ||
        market_.deckSize(CardCategory::Resource) < count * RuleConfig::kOpeningResources ||
        market_.deckSize(CardCategory::Gold) < count * RuleConfig::kOpeningGolds ||
        objectiveOrder_.size() < RuleConfig::kPublicObjectives + count * RuleConfig::kOfferedObjectives) {
        throw std::invalid_argument("Insufficient cards or objectives for setup.");
    }
    std::mt19937 random(seed ^ 0x9e3779b9U);
    portableShuffle(starters, random);
    portableShuffle(objectiveOrder_, random);
    first_ = nextIndex(random, count);
    for (std::size_t i = 0; i < count; ++i) {
        players_.emplace_back(std::move(players[i]), starters[i]);
    }
    events_.emplace_back(GameStarted{first_, rules_});
    if (rival_ && rival_->startingScore()) {
        events_.emplace_back(PointsEarned{1, rival_->startingScore()});
    }
}

const Player& Game::activePlayer() const
{
    if (phase_ == Phase::Rival || phase_ == Phase::Finished) {
        throw std::logic_error("There is no active human player.");
    }
    return players_.at(actor_);
}

std::vector<PlayerSummary> Game::scores() const
{
    std::vector<PlayerSummary> summary;
    for (const auto& player : players_) {
        summary.push_back({player.name(), player.color(), player.immediateScore(), player.hand().size(), false});
    }
    if (rival_) {
        summary.push_back({rival_->name(), {}, rival_->score(), 0, true});
    }
    return summary;
}

const std::vector<ObjectiveId>& Game::publicObjectives() const
{
    static const std::vector<ObjectiveId> empty;
    return objectivesRevealed_ ? publicObjectives_ : empty;
}

ActionResult Game::chooseStarterSide(std::size_t seat, CardSide side)
{
    if (phase_ != Phase::SetupStarter || seat != actor_) {
        return ActionResult::fail("It is not this player's starter choice.");
    }
    auto& player = players_[seat];
    auto placed = player.board_.placeStarter(catalog_, player.starterCard(), side);
    if (!placed) return placed;
    player.setStarterSide(side);
    events_.emplace_back(StarterPlaced{seat, player.starterCard(), side});
    if (++actor_ == players_.size()) dealOpening();
    return placed;
}

void Game::dealOpening()
{
    for (auto& player : players_) {
        for (int i = 0; i < RuleConfig::kOpeningResources; ++i) {
            player.addToHand(market_.draw(DrawSource::ResourceDeck).value());
        }
        for (int i = 0; i < RuleConfig::kOpeningGolds; ++i) {
            player.addToHand(market_.draw(DrawSource::GoldDeck).value());
        }
    }
    auto next = objectiveOrder_.begin();
    publicObjectives_.assign(next, next + RuleConfig::kPublicObjectives);
    next += RuleConfig::kPublicObjectives;
    objectivesRevealed_ = true;
    for (auto& player : players_) {
        player.setOfferedObjectives({next, next + RuleConfig::kOfferedObjectives});
        next += RuleConfig::kOfferedObjectives;
    }
    events_.emplace_back(ObjectivesRevealed{publicObjectives_});
    phase_ = Phase::SetupObjective;
    actor_ = 0;
}

ActionResult Game::chooseSecretObjective(std::size_t seat, std::size_t choiceIndex)
{
    if (phase_ != Phase::SetupObjective || seat != actor_ || choiceIndex >= RuleConfig::kOfferedObjectives) {
        return ActionResult::fail("Invalid secret objective choice or turn.");
    }
    auto& player = players_[seat];
    player.setSecretObjective(player.offeredObjectives().at(choiceIndex));
    events_.emplace_back(SecretObjectiveChosen{seat});
    if (++actor_ == players_.size()) {
        actor_ = first_;
        phase_ = Phase::Place;
        events_.emplace_back(TurnChanged{actor_, round_});
    }
    return ActionResult::ok();
}

ActionResult Game::place(std::size_t actor, CardId card, CardSide side, Coord where)
{
    if (phase_ != Phase::Place || actor != actor_) {
        return ActionResult::fail("It is not this player's placement step.");
    }

    auto& player = players_[actor_];
    if (!player.hasCardInHand(card)) {
        return ActionResult::fail("That card is not in your hand.");
    }
    const auto before = player.board().visibleCounts(catalog_);
    const auto placed = player.board_.place(catalog_, card, side, where);
    if (!placed) {
        return ActionResult::fail(placed.error);
    }

    player.removeFromHand(card);
    player.addPoints(placed.points);
    roundProgress_ = true;
    events_.emplace_back(CardPlaced{actor, card, side, where});
    for (const auto& [coord, corner] : placed.covered) {
        events_.emplace_back(CornerCovered{actor, coord, corner});
    }
    if (before != placed.visibleAfter) {
        events_.emplace_back(ResourceChanged{actor, before, placed.visibleAfter});
    }
    if (placed.points) {
        events_.emplace_back(PointsEarned{actor, placed.points});
    }
    completePlacement();
    return {{}, card, placed.points, std::nullopt};
}

ActionResult Game::draw(std::size_t actor, DrawSource source)
{
    if (phase_ != Phase::Draw || actor != actor_) {
        return ActionResult::fail("It is not this player's draw step.");
    }
    const auto card = market_.draw(source);
    if (!card) {
        return ActionResult::fail("That source is empty or unavailable.");
    }

    players_[actor_].addToHand(*card);
    roundProgress_ = true;
    events_.emplace_back(CardDrawn{actor, source});
    endTurn();
    return ActionResult::ok(card, 0, static_cast<int>(source));
}

bool Game::canRest() const
{
    if (phase_ != Phase::Place) {
        return false;
    }
    const auto& player = activePlayer();
    for (const auto card : player.hand()) {
        for (const auto side : {CardSide::Front, CardSide::Back}) {
            if (!player.board().legalPositions(catalog_, card, side).empty()) {
                return false;
            }
        }
    }
    return true;
}

ActionResult Game::rest(std::size_t actor)
{
    if (actor != actor_ || !canRest()) {
        return ActionResult::fail("Rest is available only when you cannot place a card.");
    }
    events_.emplace_back(PlayerRested{actor});
    completePlacement();
    return {};
}

ActionResult Game::playRival()
{
    if (phase_ != Phase::Rival || !rival_) {
        return ActionResult::fail("It is not the opponent's turn.");
    }
    ActionResult result;
    for (const auto& move : rival_->takeTurn(catalog_, market_, objectives_, publicObjectives_)) {
        roundProgress_ = true;
        events_.emplace_back(CardDrawn{actor_, move.source});
        if (move.source != DrawSource::GoldDeck && move.source != DrawSource::ResourceDeck) {
            events_.emplace_back(RivalMoved{move});
        }
        result.points += move.points;
        if (move.points) events_.emplace_back(PointsEarned{actor_, move.points});
    }
    endTurn();
    return result;
}

void Game::completePlacement()
{
    if (drawAllowed() && market_.canDrawAny() && activePlayer().hand().size() < RuleConfig::kHandSize) {
        phase_ = Phase::Draw;
    } else {
        endTurn();
    }
}

std::size_t Game::seats() const
{
    return players_.size() + (rival_ ? 1 : 0);
}

void Game::endTurn()
{
    if (stage_ == RoundStage::Regular) {
        const int points = actor_ < players_.size() ? players_[actor_].immediateScore() : rival_->score();
        if (points >= rules_.triggerScore) {
            endReason_ = EndReason::ScoreTarget;
        } else if (market_.decksEmpty()) {
            endReason_ = EndReason::EmptyDecks;
        }
        if (endReason_) {
            events_.emplace_back(EndTriggered{*endReason_});
            stage_ = RoundStage::Closing;
        }
    }

    actor_ = (actor_ + 1) % seats();
    if (actor_ == first_) {
        if (stage_ == RoundStage::Final) {
            finish();
            return;
        }
        // Score > empty decks > stalled round.
        // With no placement or draw the next round would be identical.
        if (!endReason_ && !roundProgress_) {
            endReason_ = EndReason::Stalemate;
            events_.emplace_back(EndTriggered{*endReason_});
            finish();
            return;
        }
        roundProgress_ = false;
        ++round_;
        if (stage_ == RoundStage::Closing) {
            stage_ = RoundStage::Final;
            events_.emplace_back(FinalRoundStarted{round_});
        }
    }
    events_.emplace_back(TurnChanged{actor_, round_});
    phase_ = actor_ < players_.size() ? Phase::Place : Phase::Rival;
}

void Game::finish()
{
    GameResult final;
    for (const auto& player : players_) {
        PlayerResult row{player.name(), player.color(), player.immediateScore(), {}, false};
        const auto addObjective = [&](ObjectiveId id, bool isPublic) {
            const auto& objective = objectives_.at(id);
            const int points = objective.score(player.board(), catalog_);
            row.objectives.push_back({id, objective.name(), points / objective.pointsPerMatch(),
                                      points, isPublic});
        };
        for (auto id : publicObjectives_) addObjective(id, true);
        addObjective(player.secretObjective().value(), false);
        final.rows.push_back(std::move(row));
    }
    if (rival_) {
        final.rows.push_back({rival_->name(), {}, rival_->score(), {}, true});
        const int human = final.rows.front().total();
        const int opponent = final.rows.back().total();
        final.decidedByTieBreaker = human == opponent;
        const bool rivalWins = opponent > human ||
                               (opponent == human && rival_->winsTie(human, opponent));
        final.winners = {rivalWins ? 1U : 0U};
    } else {
        const auto& rows = final.rows;
        const auto best = std::max_element(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
            return std::make_pair(a.total(), a.objectivePoints()) <
                   std::make_pair(b.total(), b.objectivePoints());
        });
        for (std::size_t i = 0; i < rows.size(); ++i) {
            if (rows[i].total() != best->total()) continue;
            if (rows[i].objectivePoints() == best->objectivePoints()) final.winners.push_back(i);
            else final.decidedByTieBreaker = true;
        }
    }
    final.sharedVictory = final.winners.size() > 1;
    result_ = std::move(final);
    phase_ = Phase::Finished;
    events_.emplace_back(GameFinished{endReason_.value(), result_->winners});
}

}  // namespace codex
