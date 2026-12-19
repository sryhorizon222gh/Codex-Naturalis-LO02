#include "achievements/tracker.hpp"

#include <algorithm>

namespace codex::achievements {

AchievementTracker::AchievementTracker(AchievementCatalog catalog, AchievementProfile profile)
    : catalog_(std::move(catalog)), profile_(std::move(profile)), saved_(profile_.save()) {}

bool AchievementTracker::isDirty() const
{
    if (saved_.unlocked != profile_.unlocked()) return true;
    for (int i = 0; i < static_cast<int>(StatKey::Count); ++i) {
        const auto key = static_cast<StatKey>(i);
        const auto it = saved_.stats.find(key);
        if (profile_.stat(key) != (it == saved_.stats.end() ? 0 : it->second)) return true;
    }
    return false;
}

bool AchievementTracker::consumeDirty()
{
    if (!isDirty()) return false;
    saved_ = profile_.save();
    return true;
}

void AchievementTracker::bindSeats(const Game& game)
{
    automated_.clear();
    if (nextAutomated_) {
        automated_.swap(*nextAutomated_);
        nextAutomated_.reset();
        automated_.erase(automated_.lower_bound(game.playerCount()), automated_.end());
    }
}

std::vector<UnlockNotice> AchievementTracker::beginMatch(const Game& game)
{
    bindSeats(game);
    cursor_ = 0;
    match_.reset();
    matchUnlocks_.clear();
    runningScore_.assign(game.scores().size(), 0);
    seats_.assign(game.playerCount(), Seat{});
    activeSeat_ = game.firstPlayer();
    scoreAtTrigger_.clear();
    maxScoreAtTrigger_ = 0;
    finished_ = false;
    pending_.reset();
    return observe(game);
}

void AchievementTracker::resync(const Game& game, std::size_t committedEvents, bool clearMatchUnlocks)
{
    if (nextAutomated_ || seats_.size() != game.playerCount()) bindSeats(game);
    cursor_ = 0;
    match_.reset();
    if (clearMatchUnlocks) matchUnlocks_.clear();
    runningScore_.assign(game.scores().size(), 0);
    seats_.assign(game.playerCount(), Seat{});
    activeSeat_ = game.firstPlayer();
    scoreAtTrigger_.clear();
    maxScoreAtTrigger_ = 0;
    finished_ = false;
    pending_.reset();

    const auto& events = game.events();
    const auto limit = std::min(committedEvents, events.size());
    {
        struct ScratchProfile {
            AchievementProfile& live;
            AchievementProfile scratch;
            explicit ScratchProfile(AchievementProfile& profile) : live(profile) { std::swap(live, scratch); }
            ~ScratchProfile() { std::swap(live, scratch); }
        } guard(profile_);
        while (cursor_ < limit) process(game, events[cursor_++]);
        flushPending(game.catalog());
    }
    match_.reset();
}

std::vector<UnlockNotice> AchievementTracker::observe(const Game& game, bool allowCumulative)
{
    if (runningScore_.empty()) {
        if (allowCumulative) return beginMatch(game);
        resync(game, 0);
    }
    const auto& events = game.events();
    {
        struct BranchProfile {
            AchievementProfile& live;
            AchievementProfile*& real;
            AchievementProfile scratch;
            ~BranchProfile() {
                if (real) std::swap(live, *real);
                real = nullptr;
            }
        } guard{profile_, finishProfile_, {}};
        if (!allowCumulative) {
            std::swap(profile_, guard.scratch);
            finishProfile_ = &guard.scratch;
        }
        while (cursor_ < events.size()) process(game, events[cursor_++]);
        // Game::place emits the complete placement before returning.
        flushPending(game.catalog());
    }
    std::vector<UnlockNotice> notices;
    for (const auto& item : catalog_) {
        if (item.evaluate(profile_, match_))
            notices.push_back({item.id(), item.name(), item.description(), item.category(), item.isHidden()});
    }
    matchUnlocks_.insert(matchUnlocks_.end(), notices.begin(), notices.end());
    return notices;
}

void AchievementTracker::place(const CardCatalog& cards, const CardPlaced& event)
{
    if (!human(event.seat)) return;
    auto& seat = seats_[event.seat];
    const auto& card = cards.at(event.card);
    profile_.addStat(StatKey::CardsPlayed);
    if (auto kingdom = card.kingdom()) {
        constexpr StatKey keys[] = {StatKey::KingdomPlant, StatKey::KingdomAnimal,
                                    StatKey::KingdomFungi, StatKey::KingdomInsect};
        profile_.addStat(keys[static_cast<unsigned>(*kingdom)]);
    }
    if (card.category() == CardCategory::Gold && event.side == CardSide::Front)
        profile_.addStat(StatKey::GoldFrontPlayed);
    ++seat.placedCards;
    if (event.side != CardSide::Back) seat.placedAllBack = false;
    seat.boardFaces[event.where] = {event.card, event.side};
    seat.minX = std::min(seat.minX, event.where.x);
    seat.maxX = std::max(seat.maxX, event.where.x);
    seat.minY = std::min(seat.minY, event.where.y);
    seat.maxY = std::max(seat.maxY, event.where.y);
    if (seat.maxX - seat.minX >= 8 || seat.maxY - seat.minY >= 8) match_.setFlag("grand_scroll");
    pending_ = PendingPlacement{event, 0, 0, std::nullopt};
}

void AchievementTracker::cover(const CardCatalog& cards, const CornerCovered& event)
{
    if (!human(event.seat)) return;
    profile_.addStat(StatKey::CornersCovered);
    if (pending_ && pending_->placement.seat == event.seat) ++pending_->coveredCount;
    auto& seat = seats_[event.seat];
    const auto it = seat.boardFaces.find(event.tile);
    if (it != seat.boardFaces.end() && event.corner < 4) {
        const auto& [id, side] = it->second;
        const auto symbol = cards.at(id).face(side).corners[event.corner].symbol;
        if (symbol && isObject(*symbol)) match_.setFlag("heavy_heart");
    }
    if (event.tile == Coord{0, 0} && seat.starterCovered < 4 && ++seat.starterCovered == 4)
        match_.setFlag("crowned_starter");
}

void AchievementTracker::flushPending(const CardCatalog& cards)
{
    if (!pending_) return;
    const auto& p = *pending_;
    if (p.coveredCount >= 4) match_.setFlag("four_corner_lock");
    if (p.points >= 6) match_.setFlag("jackpot");
    const auto& card = cards.at(p.placement.card);
    if (p.placement.side == CardSide::Front && card.category() == CardCategory::Gold &&
        p.after && !p.after->contains(card.cost(CardSide::Front)))
        match_.setFlag("burn_the_bridge");
    pending_.reset();
}

void AchievementTracker::process(const Game& game, const GameEvent& event)
{
    if (auto corner = std::get_if<CornerCovered>(&event)) return cover(game.catalog(), *corner);
    if (auto change = std::get_if<ResourceChanged>(&event)) {
        if (!human(change->seat)) return;
        for (auto symbol : {Symbol::Plant, Symbol::Animal, Symbol::Fungi, Symbol::Insect})
            if (change->after.count(symbol) >= 10) match_.setFlag("monoculture");
        if (pending_ && pending_->placement.seat == change->seat) pending_->after = change->after;
        return;
    }
    if (auto earned = std::get_if<PointsEarned>(&event)) {
        if (earned->seat < runningScore_.size()) runningScore_[earned->seat] += earned->points;
        if (pending_ && pending_->placement.seat == earned->seat) pending_->points += earned->points;
        return;
    }

    flushPending(game.catalog());
    if (auto turn = std::get_if<TurnChanged>(&event)) {
        activeSeat_ = turn->seat;
    } else if (auto starter = std::get_if<StarterPlaced>(&event)) {
        if (human(starter->seat))
            seats_[starter->seat].boardFaces[{0, 0}] = {starter->card, starter->side};
    } else if (auto placed = std::get_if<CardPlaced>(&event)) {
        place(game.catalog(), *placed);
    } else if (auto draw = std::get_if<CardDrawn>(&event)) {
        if (!human(draw->seat)) return;
        auto& seat = seats_[draw->seat];
        ++seat.drawnCards;
        if (draw->source != DrawSource::ResourceDeck && draw->source != DrawSource::GoldDeck)
            seat.drewOnlyDecks = false;
    } else if (auto rest = std::get_if<PlayerRested>(&event)) {
        if (human(rest->seat)) match_.setFlag("no_way_out");
    } else if (auto end = std::get_if<EndTriggered>(&event)) {
        if (scoreAtTrigger_.empty()) {
            scoreAtTrigger_ = runningScore_;
            maxScoreAtTrigger_ = *std::max_element(runningScore_.begin(), runningScore_.end());
        }
        if (human(activeSeat_) && end->reason == EndReason::EmptyDecks) match_.setFlag("empty_shelves");
    } else if (std::holds_alternative<GameFinished>(event) && !finished_) {
        finished_ = true;
        if (game.result()) {
            if (finishProfile_) std::swap(profile_, *finishProfile_);
            finish(game, *game.result());
            if (finishProfile_) std::swap(profile_, *finishProfile_);
        }
    }
}

void AchievementTracker::finish(const Game& game, const GameResult& result)
{
    if (automated_.size() == seats_.size()) return;
    profile_.addStat(StatKey::GamesCompleted);
    for (std::size_t i = 0; i < seats_.size(); ++i) {
        if (!human(i)) continue;
        const auto& row = result.rows[i];
        if (row.total() >= 30) match_.setFlag("off_the_track");
        bool all = !row.objectives.empty();
        for (const auto& objective : row.objectives) {
            profile_.addStat(StatKey::ObjectiveMatches, objective.matches);
            if (objective.matches < 1) all = false;
            if (objective.matches >= 3) match_.setFlag("triple_harmony");
        }
        if (all) match_.setFlag("full_codex");
    }

    bool humanWon = false;
    for (auto w : result.winners) {
        if (!human(w) || result.rows[w].isRival) continue;
        humanWon = true;
        const auto& seat = seats_[w];
        if (!scoreAtTrigger_.empty() && scoreAtTrigger_[w] < maxScoreAtTrigger_) match_.setFlag("comeback");
        if (seat.placedCards && seat.placedAllBack) match_.setFlag("blank_codex");
        if (seat.drawnCards && seat.drewOnlyDecks) match_.setFlag("blind_faith");
        if (!result.rows[w].objectivePoints()) match_.setFlag("pure_track");
        if (result.winners.size() == 1 && !result.sharedVictory && !result.decidedByTieBreaker &&
            result.rows.size() >= 2) {
            int runnerUp = 0;
            for (std::size_t i = 0; i < result.rows.size(); ++i)
                if (i != w) runnerUp = std::max(runnerUp, result.rows[i].total());
            if (result.rows[w].total() - runnerUp == 1) match_.setFlag("by_a_hair");
        }
    }
    if (humanWon) profile_.addStat(StatKey::GamesWon);
    if (game.rival() && game.rival()->name() == "Tybor") {
        if (humanWon) {
            constexpr StatKey wins[] = {StatKey::TyborWinsEasy, StatKey::TyborWinsStandard, StatKey::TyborWinsHard};
            profile_.addStat(wins[static_cast<unsigned>(game.rules().rivalDifficulty)]);
        }
        if (result.decidedByTieBreaker && !humanWon) match_.setFlag("monks_privilege");
    } else if (humanWon) {
        if (result.decidedByTieBreaker) match_.setFlag("tie_breaker");
        if (result.sharedVictory) match_.setFlag("shared_glory");
    }
}

}  // namespace codex::achievements
