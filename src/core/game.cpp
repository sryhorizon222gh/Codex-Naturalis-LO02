#include "core/game.hpp"

#include <algorithm>
#include <numeric>
#include <random>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace canopy {

namespace {

ActionResult rejected(std::string reason)
{
    return {std::move(reason), std::nullopt, 0, std::nullopt};
}

}  // namespace

int ResultRow::goalPoints() const
{
    return std::accumulate(goals.begin(), goals.end(), 0, [](int subtotal, const GoalScore& goal) {
        return subtotal + goal.points;
    });
}

int ResultRow::total() const
{
    return immediate + goalPoints();
}

std::vector<std::size_t> winners(const std::vector<ResultRow>& rows, bool solo)
{
    std::vector<std::size_t> selected;
    std::tuple<int, int> best{};
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto rank = std::make_tuple(rows[i].total(), solo ? 0 : rows[i].goalPoints());
        if (selected.empty() || rank > best) {
            best = rank;
            selected.clear();
        }
        if (rank == best) {
            selected.push_back(i);
        }
    }
    return selected;
}

Game::Game(std::vector<std::string> names, std::uint32_t seed, RuleConfig rules)
    : Game(rules.base ? baseCatalog() : makeCatalog(rules.atlas, names.size() == 1), names, std::nullopt, seed, rules)
{
}

Game::Game(Catalog catalog, std::vector<std::string> names, std::optional<DeckOrder> supply,
           std::uint32_t seed, RuleConfig rules)
    : catalog_(std::move(catalog)),
      rival_(names.size() == 1 ? std::optional<Rival>{Rival{}} : std::nullopt),
      market_(catalog_, [&] {
          auto decks = supply ? std::move(*supply) : shuffledSupply(catalog_, seed);
          if (rules.opponent == Opponent::Ranger) return decks;
          if (!rival_ || (!rules.atlas && !rules.base) || rules.regularRounds) {
              throw std::invalid_argument("Tybor requires a solo classic Atlas game.");
          }
          return prepareTybor(catalog_, std::move(decks), *rival_, rules.opponent);
      }()),
      rules_(rules)
{
    if (rules.base && (rules.atlas || rules.regularRounds || (rival_ && !isTybor())))
        throw std::invalid_argument("Base play requires normal pace and Tybor for solo.");
    if (names.empty() || names.size() > 4 || (rules_.regularRounds && *rules_.regularRounds < 1) || rules_.triggerScore < 1 ||
        std::any_of(names.begin(), names.end(), [](const std::string& name) { return name.empty(); })) {
        throw std::invalid_argument("Choose 1 to 4 players, nonempty names and valid limits.");
    }

    auto camps = catalog_.ids(Kind::Base);
    if (camps.size() < names.size() ||
        market_.deckSize(Kind::Field) < names.size() * RuleConfig::openingFields ||
        market_.deckSize(Kind::Survey) < names.size() * RuleConfig::openingSurveys) {
        throw std::invalid_argument("The supply cannot deal an opening hand to each player.");
    }

    std::mt19937 random(seed ^ 0x9e3779b9U);
    std::shuffle(camps.begin(), camps.end(), random);
    std::vector<std::size_t> objectives(objectivesTable().size());
    std::iota(objectives.begin(), objectives.end(), std::size_t{0});
    std::shuffle(objectives.begin(), objectives.end(), random);
    std::copy_n(objectives.begin(), publicGoals_.size(), publicGoals_.begin());
    auto nextGoal = objectives.begin() + publicGoals_.size();
    first_ = std::uniform_int_distribution<std::size_t>(0, names.size() - 1)(random);

    for (std::size_t i = 0; i < names.size(); ++i) {
        Player player{std::move(names[i]), camps[i], {}, std::nullopt, {}, {}, 0};
        std::copy_n(nextGoal, player.offeredGoals.size(), player.offeredGoals.begin());
        nextGoal += player.offeredGoals.size();
        for (int slot = 0; slot < RuleConfig::handSize; ++slot) {
            const auto source = slot < RuleConfig::openingFields ? Source::FieldDeck : Source::SurveyDeck;
            player.hand.push_back(*market_.draw(source));
        }
        players_.push_back(std::move(player));
    }
    events_.emplace_back(GameStarted{first_, rules_});
    if (isTybor() && rival_->points) {
        events_.emplace_back(PointsEarned{1, rival_->points});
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
        summary.push_back({player.name, player.immediate, player.hand.size()});
    }
    if (rival_) {
        summary.push_back({isTybor() ? "Tybor" : "Ranger", rival_->points, 0});
    }
    return summary;
}

ActionResult Game::setup(std::size_t actor, Side campSide, std::size_t goalChoice)
{
    if (phase_ != Phase::Setup || actor != actor_) {
        return rejected("It is not this player's setup step.");
    }
    if (campSide != Side::Front && campSide != Side::Back) {
        return rejected("Unknown camp side.");
    }
    if (goalChoice >= RuleConfig::offeredGoalCount) {
        return rejected("Choose one of the two private goals.");
    }
    auto& player = players_[actor_];
    player.board.start(catalog_, player.camp, campSide);
    player.privateGoal = player.offeredGoals[goalChoice];
    events_.emplace_back(CampPlaced{actor, player.camp, campSide});
    events_.emplace_back(ResourceChanged{actor, {}, player.board.visible(catalog_)});
    ++actor_;
    if (actor_ == players_.size()) {
        actor_ = first_;
        phase_ = Phase::Place;
        events_.emplace_back(TurnChanged{actor_, round_});
    }
    return {};
}

ActionResult Game::place(std::size_t actor, CardId card, Side side, Coord where)
{
    if (phase_ != Phase::Place || actor != actor_) {
        return rejected("It is not this player's placement step.");
    }

    auto& player = players_[actor_];
    const auto inHand = std::find(player.hand.begin(), player.hand.end(), card);
    if (inHand == player.hand.end()) {
        return rejected("That card is not in your hand.");
    }
    const auto before = player.board.visible(catalog_);
    const auto placed = player.board.place(catalog_, card, side, where);
    if (!placed) {
        return rejected(placed.error);
    }

    player.hand.erase(inHand);
    player.immediate += placed.points;
    roundProgress_ = true;
    events_.emplace_back(CardPlaced{actor, card, side, where});
    for (const auto& [coord, corner] : placed.covered) {
        events_.emplace_back(CornerCovered{actor, coord, corner});
    }
    if (before != placed.after) {
        events_.emplace_back(ResourceChanged{actor, before, placed.after});
    }
    if (placed.points) {
        events_.emplace_back(PointsEarned{actor, placed.points});
    }
    completePlacement();
    return {{}, card, placed.points, std::nullopt};
}

ActionResult Game::draw(std::size_t actor, Source source)
{
    if (phase_ != Phase::Draw || actor != actor_) {
        return rejected("It is not this player's draw step.");
    }
    const auto card = market_.draw(source);
    if (!card) {
        return rejected("That source is empty or unavailable.");
    }

    players_[actor_].hand.push_back(*card);
    roundProgress_ = true;
    events_.emplace_back(CardDrawn{actor, source});
    endTurn();
    return {{}, card, 0, source};
}

bool Game::canRest() const
{
    if (phase_ != Phase::Place) {
        return false;
    }
    const auto& player = activePlayer();
    for (const auto card : player.hand) {
        for (const auto side : {Side::Front, Side::Back}) {
            if (!player.board.legalPositions(catalog_, card, side).empty()) {
                return false;
            }
        }
    }
    return true;
}

ActionResult Game::rest(std::size_t actor)
{
    if (actor != actor_ || !canRest()) {
        return rejected("Rest is available only when you cannot place a card.");
    }
    events_.emplace_back(PlayerRested{actor});
    if (drawAllowed() && market_.canDraw() && activePlayer().hand.size() < RuleConfig::handSize) {
        phase_ = Phase::Draw;
    } else {
        endTurn();
    }
    return {};
}

ActionResult Game::playRival()
{
    if (phase_ != Phase::Rival || !rival_) {
        return rejected("It is not the opponent's turn.");
    }

    ActionResult result;
    if (isTybor()) {
        for (const bool right : {false, true}) {
            const auto move = takeColumn(catalog_, market_, *rival_, publicGoals_, right);
            if (!move) continue;
            roundProgress_ = true;
            events_.emplace_back(CardDrawn{actor_, move->source});
            events_.emplace_back(*move);
            result.points += move->points;
            if (move->points) events_.emplace_back(PointsEarned{actor_, move->points});
        }
        endTurn();
        return result;
    }
    result.source = chooseRivalDraw(catalog_, market_, *rival_);
    if (result.source) {
        result.card = market_.draw(*result.source);
        const auto& card = catalog_.at(*result.card);
        auto& visits = rival_->habitatVisits.at(static_cast<std::size_t>(card.habitat));
        const int diversity = visits == 0 ? 1 : 0;
        ++visits;
        result.points = (card.kind == Kind::Survey ? 2 : 1) + diversity;
        rival_->drafted.push_back(*result.card);
        rival_->diversityPoints += diversity;
        rival_->points += result.points;
        roundProgress_ = true;
        events_.emplace_back(CardDrawn{actor_, *result.source});
        events_.emplace_back(PointsEarned{actor_, result.points});
    }
    endTurn();
    return result;
}

void Game::completePlacement()
{
    if (drawAllowed() && market_.canDraw()) {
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
        const int points = actor_ < players_.size() ? players_[actor_].immediate : rival_->points;
        if (points >= rules_.scoreTarget(rival_.has_value())) {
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
        // Score > empty decks > stalled round > optional round cap.
        // With no placement or draw the next round would be identical.
        if (!endReason_ && !roundProgress_) {
            endReason_ = EndReason::Stalemate;
            events_.emplace_back(EndTriggered{*endReason_});
            finish();
            return;
        }
        roundProgress_ = false;
        if (!endReason_ && rules_.regularRounds && round_ >= *rules_.regularRounds) {
            endReason_ = EndReason::RoundLimit;
            events_.emplace_back(EndTriggered{*endReason_});
            stage_ = RoundStage::Closing;
        }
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
    Result final;
    for (const auto& player : players_) {
        ResultRow row{player.name, player.immediate, {}};
        for (const auto goal : publicGoals_) {
            row.goals.push_back(scoreGoal(catalog_, player.board, objectivesTable().at(goal)));
        }
        row.goals.push_back(scoreGoal(catalog_, player.board, objectivesTable().at(*player.privateGoal)));
        final.rows.push_back(std::move(row));
    }
    if (isTybor()) {
        final.rows.push_back({"Tybor", rival_->points, {}});
    } else if (rival_) {
        final.rows.push_back({"Ranger", rival_->points - rival_->diversityPoints,
                              {{"Habitat diversity", rival_->diversityPoints,
                                rival_->diversityPoints}}});
    }
    if (isTybor()) {
        final.winners = {tyborWinner(final.rows[0].total(), final.rows[1].total())};
    } else {
        final.winners = winners(final.rows, rival_.has_value());
    }
    result_ = std::move(final);
    phase_ = Phase::Finished;
    events_.emplace_back(GameFinished{endReason_.value(), result_->winners});
}

}  // namespace canopy
