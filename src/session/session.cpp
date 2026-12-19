#include "session/session.hpp"

#include <algorithm>
#include <charconv>
#include <stdexcept>

namespace codex::session {

bool isValidAiSeatType(std::string_view type)
{
    return type == "random" || type == "greedy" || type == "heuristic";
}

static void validateAiSeats(const MatchConfig& config, std::size_t count)
{
    for (const auto& [seat, type] : config.aiSeats)
        if (count <= 1 || seat >= count || !isValidAiSeatType(type))
            throw std::invalid_argument("Invalid AI seat.");
}

namespace {
using View = std::string_view;

constexpr auto legacyError = "Incompatible legacy save format (version 1); card catalog was updated.";

bool isValidCatalogFingerprint(View s)
{
    return s.size() == 16 && std::all_of(s.begin(), s.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    });
}

constexpr auto soloError = "Solo matches always allow undo.";

const char* sideName(CardSide side) { return side == CardSide::Front ? "Front" : "Back"; }
const char* sideCode(CardSide side) { return side == CardSide::Front ? "f" : "b"; }

struct DrawInfo {
    DrawSource source;
    const char* code;
    const char* label;
};

constexpr DrawInfo draws[] = {
    {DrawSource::ResourceA, "ResourceA", "Resource slot A"},
    {DrawSource::ResourceB, "ResourceB", "Resource slot B"},
    {DrawSource::ResourceDeck, "ResourceDeck", "Resource deck"},
    {DrawSource::GoldA, "GoldA", "Gold slot A"},
    {DrawSource::GoldB, "GoldB", "Gold slot B"},
    {DrawSource::GoldDeck, "GoldDeck", "Gold deck"},
};

const DrawInfo& drawInfo(DrawSource source)
{
    for (const auto& item : draws)
        if (item.source == source) return item;
    throw std::invalid_argument("Invalid draw source.");
}
}  // namespace

std::string ChooseStarterCommand::describe(const std::vector<PlayerConfig>& players) const
{
    return players.at(seat_).name + " chose starter " + sideName(side_);
}

std::string ChooseStarterCommand::serialize() const
{
    return "starter " + std::to_string(seat_) + " " + sideCode(side_);
}

std::string ChooseObjectiveCommand::describe(const std::vector<PlayerConfig>& players) const
{
    return players.at(seat_).name + " chose secret objective";
}

std::string ChooseObjectiveCommand::serialize() const
{
    return "objective " + std::to_string(seat_) + " " + std::to_string(choiceIndex_);
}

std::string PlaceCardCommand::describe(const std::vector<PlayerConfig>& players) const
{
    return players.at(seat_).name + " placed #" + std::to_string(card_) + " (" + sideName(side_) +
           ") at (" + std::to_string(where_.x) + ", " + std::to_string(where_.y) + ")";
}

std::string PlaceCardCommand::serialize() const
{
    return "place " + std::to_string(seat_) + " " + std::to_string(card_) + " " + sideCode(side_) +
           " " + std::to_string(where_.x) + " " + std::to_string(where_.y);
}

std::string DrawCardCommand::describe(const std::vector<PlayerConfig>& players) const
{
    return players.at(seat_).name + " drew from " + drawInfo(source_).label;
}

std::string DrawCardCommand::serialize() const
{
    return "draw " + std::to_string(seat_) + " " + drawInfo(source_).code;
}

std::string RestCommand::describe(const std::vector<PlayerConfig>& players) const
{
    return players.at(seat_).name + " rested";
}

std::string RestCommand::serialize() const
{
    return "rest " + std::to_string(seat_);
}

std::string RivalTurnCommand::describe(const std::vector<PlayerConfig>&) const
{
    return "Rival took turn";
}

std::string RivalTurnCommand::serialize() const
{
    return "rival";
}

namespace {
template<class T>
T number(View text)
{
    T value{};
    if (!text.empty()) {
        const auto end = text.data() + text.size();
        auto result = std::from_chars(text.data(), end, value);
        if (result.ec == std::errc{} && result.ptr == end) return value;
    }
    throw std::invalid_argument("Invalid number.");
}

bool boolean(View text)
{
    if (text == "0" || text == "1") return number<int>(text) == 1;
    throw std::invalid_argument("Expected 0 or 1.");
}

CardSide sideFrom(View text)
{
    if (text == "f") return CardSide::Front;
    if (text == "b") return CardSide::Back;
    throw std::invalid_argument("Invalid card side.");
}

View take(View& text, char delimiter)
{
    auto pos = text.find(delimiter);
    auto part = text.substr(0, pos);
    text.remove_prefix(pos == text.npos ? text.size() : pos + 1);
    return part;
}

std::unique_ptr<MatchCommand> parseAction(View text)
{
    if (text == "rival") return std::make_unique<RivalTurnCommand>();
    auto type = take(text, ' ');
    if (type == "rest") return std::make_unique<RestCommand>(number<std::size_t>(text));
    auto seat = number<std::size_t>(take(text, ' '));
    if (type == "starter") return std::make_unique<ChooseStarterCommand>(seat, sideFrom(text));
    if (type == "objective") {
        const auto choice = number<std::size_t>(text);
        if (choice >= RuleConfig::kOfferedObjectives) throw std::invalid_argument("Invalid objective choice.");
        return std::make_unique<ChooseObjectiveCommand>(seat, choice);
    }
    if (type == "place") {
        auto card = number<CardId>(take(text, ' '));
        auto side = sideFrom(take(text, ' '));
        Coord where{number<int>(take(text, ' ')), number<int>(text)};
        return std::make_unique<PlaceCardCommand>(seat, card, side, where);
    }
    if (type == "draw") {
        for (const auto& item : draws)
            if (text == item.code) return std::make_unique<DrawCardCommand>(seat, item.source);
    }
    throw std::invalid_argument("Invalid action.");
}

std::string escape(View name)
{
    std::string result;
    for (char c : name) {
        if (c == '%') result += "%25";
        else if (c == '\r') result += "%0D";
        else if (c == '\n') result += "%0A";
        else result += c;
    }
    return result;
}

PlayerConfig parsePlayer(View text)
{
    if (text.find('|') == text.npos) throw std::invalid_argument("Missing player separator.");
    auto color = take(text, '|');
    std::string name;
    while (!text.empty()) {
        if (text.front() != '%') {
            name += text.front();
            text.remove_prefix(1);
            continue;
        }
        auto code = text.substr(0, 3);
        if (code == "%25") name += '%';
        else if (code == "%0D") name += '\r';
        else if (code == "%0A") name += '\n';
        else throw std::invalid_argument("Invalid player name escape.");
        text.remove_prefix(3);
    }
    for (auto c : {PawnColor::Red, PawnColor::Blue, PawnColor::Green, PawnColor::Yellow})
        if (color == toString(c)) return {name, c};
    throw std::invalid_argument("Invalid pawn color.");
}

constexpr const char* difficulties[] = {"easy", "standard", "hard"};
}  // namespace

std::string serializeRecord(const MatchRecord& record)
{
    if (!isValidCatalogFingerprint(record.catalogFingerprint))
        throw std::invalid_argument("Invalid catalog fingerprint.");
    const auto& rules = record.config.rules;
    std::string result = "version=" + std::to_string(record.version);
    result += "\ncatalog_version=" + std::to_string(record.catalogVersion);
    result += "\ncatalog_fingerprint=" + record.catalogFingerprint;
    result += "\nexpansion=";
    result += expansions::toString(record.config.expansion);
    result += "\nseed=" + std::to_string(record.seed);
    result += "\ntrigger_score=" + std::to_string(rules.triggerScore);
    result += "\ndraw_on_final_round=" + std::to_string(rules.drawOnFinalRound);
    result += "\nrival_difficulty=";
    result += difficulties[static_cast<unsigned>(rules.rivalDifficulty)];
    result += "\nundo_allowed=" + std::to_string(record.config.undoAllowed);
    result += "\ncursor=" + std::to_string(record.cursor);
    result += "\ncommitted_cursor=" + std::to_string(record.committedCursor) + "\n";
    for (const auto& player : record.players)
        result += std::string("player=") + toString(player.color) + "|" + escape(player.name) + "\n";
    for (const auto& [seat, kind] : record.config.aiSeats)
        result += "ai_seat=" + std::to_string(seat) + "|" + kind + "\n";
    for (const auto& action : record.actions) {
        if (!action) throw std::invalid_argument("Missing action.");
        result += "action=" + action->serialize() + "\n";
    }
    return result;
}

RecordParseResult deserializeRecord(View text)
{
    try {
        MatchRecord record;
        std::map<View, View> fields;
        while (!text.empty()) {
            auto line = take(text, '\n');
            if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
            if (line.empty()) continue;
            if (line.find('=') == line.npos) return {{}, "Missing '='."};
            auto key = take(line, '=');
            if (key == "player") record.players.push_back(parsePlayer(line));
            else if (key == "ai_seat") {
                const auto seat = number<std::size_t>(take(line, '|'));
                if (!record.config.aiSeats.emplace(seat, line).second) return {{}, "Duplicate AI seat."};
            } else if (key == "action") record.actions.push_back(parseAction(line));
            else if (!fields.emplace(key, line).second) return {{}, "Duplicate field."};
        }
        auto field = [&](View key) {
            auto it = fields.find(key);
            if (it == fields.end()) throw std::invalid_argument("Missing field " + std::string(key));
            auto value = it->second;
            fields.erase(it);
            return value;
        };
        record.version = number<int>(field("version"));
        if (record.version == 1) return {{}, legacyError};
        if (record.version != kMatchRecordVersion) return {{}, "Unsupported version."};
        if (!fields.count("catalog_version") || field("catalog_version") != std::to_string(kStandardCatalogVersion))
            return {{}, "Incompatible card catalog version."};
        record.catalogVersion = kStandardCatalogVersion;
        if (fields.count("catalog_fingerprint")) record.catalogFingerprint = field("catalog_fingerprint");
        if (!isValidCatalogFingerprint(record.catalogFingerprint)) return {{}, "Invalid catalog fingerprint."};
        auto expansion = expansions::expansionFrom(field("expansion"));
        if (!expansion) return {{}, "Invalid expansion."};
        record.config.expansion = *expansion;
        record.seed = number<std::uint32_t>(field("seed"));
        auto& rules = record.config.rules;
        rules.triggerScore = number<int>(field("trigger_score"));
        if (rules.triggerScore < 1) return {{}, "Invalid trigger score."};
        rules.drawOnFinalRound = boolean(field("draw_on_final_round"));
        auto difficulty = field("rival_difficulty");
        if (difficulty == difficulties[0]) rules.rivalDifficulty = RivalDifficulty::Easy;
        else if (difficulty == difficulties[2]) rules.rivalDifficulty = RivalDifficulty::Hard;
        else if (difficulty != difficulties[1]) return {{}, "Invalid rival difficulty."};
        record.config.undoAllowed = boolean(field("undo_allowed"));
        record.cursor = number<std::size_t>(field("cursor"));
        record.committedCursor = number<std::size_t>(field("committed_cursor"));
        if (!fields.empty()) return {{}, "Unknown field."};
        if (record.players.empty() || record.players.size() > 4) return {{}, "Invalid player count."};
        validateAiSeats(record.config, record.players.size());
        if (record.players.size() == 1 && !record.config.undoAllowed) return {{}, soloError};
        if (record.cursor > record.actions.size()) return {{}, "Invalid cursor."};
        return {std::move(record), {}};
    } catch (const std::invalid_argument& error) {
        return {{}, error.what()};
    }
}

MatchSession::MatchSession(std::vector<PlayerConfig> players, std::uint32_t seed, MatchConfig config)
    : config_(config), players_(std::move(players)), seed_(seed)
{
    validateAiSeats(config_, players_.size());
    if (players_.size() == 1 && !config_.undoAllowed) throw std::invalid_argument(soloError);
    rebuild(0);
    for (std::size_t i = 0; i < players_.size(); ++i)
        players_[i].name = game_->playerAt(i).name();
}

void MatchSession::rebuild(std::size_t target)
{
    auto fresh = std::make_unique<Game>(expansions::createGame(config_.expansion, players_, seed_, config_.rules));
    const auto prefix = std::min(target, committedCursor_);
    auto events = fresh->events().size();
    for (std::size_t i = 0; i < target; ++i) {
        auto result = actions_[i]->execute(*fresh);
        if (!result) throw std::invalid_argument("Action " + std::to_string(i) + ": " + result.error);
        if (i + 1 == prefix) events = fresh->events().size();
    }
    game_ = std::move(fresh);
    cursor_ = target;
    committedEvents_ = events;
    branchEventStart_ = committedEvents_;
}

SessionLoadResult MatchSession::fromRecord(MatchRecord record)
{
    if (record.version == 1) return {{}, legacyError};
    if (record.version != kMatchRecordVersion) return {{}, "Unsupported version."};
    if (record.catalogVersion != kStandardCatalogVersion) return {{}, "Incompatible card catalog version."};
    if (!isValidCatalogFingerprint(record.catalogFingerprint)) return {{}, "Invalid catalog fingerprint."};
    if (record.cursor > record.actions.size() ||
        record.players.empty() || record.players.size() > 4) return {{}, "Invalid match record."};
    for (const auto& action : record.actions)
        if (!action) return {{}, "Missing action."};
    try {
        MatchSession session(std::move(record.players), record.seed, record.config);
        if (record.catalogFingerprint != catalogFingerprintHex(session.game_->catalog(), session.game_->objectives()))
            return {{}, "Incompatible catalog fingerprint; card or objective data has changed."};
        session.actions_ = std::move(record.actions);
        session.committedCursor_ = record.committedCursor;
        if (record.cursor < session.actionCount()) session.rebuild(session.actionCount());
        session.rebuild(record.cursor);
        return {std::move(session), {}};
    } catch (const std::exception& error) {
        return {{}, error.what()};
    }
}

MatchRecord MatchSession::toRecord() const
{
    MatchRecord record;
    record.version = kMatchRecordVersion;
    record.catalogVersion = kStandardCatalogVersion;
    record.catalogFingerprint = catalogFingerprintHex(game_->catalog(), game_->objectives());
    record.config = config_;
    record.players = players_;
    record.seed = seed_;
    record.cursor = cursor_;
    record.committedCursor = committedCursor_;
    for (const auto& action : actions_) record.actions.push_back(action->clone());
    return record;
}

MatchSession MatchSession::clone() const
{
    auto result = fromRecord(toRecord());
    if (!result.session) throw std::logic_error(result.error);
    result.session->revision_ = revision_;
    result.session->redoStops_ = redoStops_;
    return std::move(*result.session);
}

ActionResult MatchSession::execute(std::unique_ptr<MatchCommand> command)
{
    if (!command) return ActionResult::fail("Missing command.");
    const auto prevEvents = game_->events().size();
    auto result = command->execute(*game_);
    if (!result) return result;
    redoStops_.clear();
    actions_.resize(cursor_);
    actions_.push_back(std::move(command));
    ++cursor_;
    // A branch can replace an action already counted in the persistent profile.
    if (cursor_ <= committedCursor_) {
        committedEvents_ = game_->events().size();
        branchEventStart_ = prevEvents;
        ++revision_;
    }
    return result;
}

bool MatchSession::automatic(const MatchCommand& command) const
{
    const auto seat = command.seat();
    return command.isRival() || (seat && config_.aiSeats.count(*seat));
}

std::optional<std::size_t> MatchSession::undoTarget() const
{
    if (!undoAllowed() || game_->phase() == Phase::Finished) return {};
    // A caller stepping inside an unfinished AI response still needs single-step
    // history. At a human prompt, undo the last human command and all responses.
    if (cursor_ && config_.aiSeats.count(game_->actor())) return cursor_ - 1;
    for (auto i = cursor_; i > 0; --i)
        if (!automatic(*actions_[i - 1])) return i - 1;
    return {};
}

bool MatchSession::canUndo() const
{
    return undoTarget().has_value();
}

bool MatchSession::canRedo() const
{
    return undoAllowed() && game_->phase() != Phase::Finished && cursor_ < actionCount();
}

bool MatchSession::undo()
{
    const auto target = undoTarget();
    if (!target) return false;
    redoStops_.push_back(cursor_);
    rebuild(*target);
    ++revision_;
    return true;
}

bool MatchSession::redo()
{
    if (!canRedo()) return false;
    if (redoStops_.empty()) return seek(afterResponses(cursor_ + 1));
    rebuild(redoStops_.back());
    redoStops_.pop_back();
    ++revision_;
    return true;
}

std::size_t MatchSession::afterResponses(std::size_t target) const
{
    while (target < actionCount() && automatic(*actions_[target])) ++target;
    return target;
}

bool MatchSession::resumeResponses()
{
    const auto target = afterResponses(cursor_);
    return target != cursor_ && seek(target);
}

bool MatchSession::seek(std::size_t target)
{
    if (target > actionCount()) return false;
    rebuild(target);
    redoStops_.clear();
    ++revision_;
    return true;
}

void MatchSession::sync(SessionObserver& observer, bool fresh, bool loaded)
{
    if (fresh) {
        observer.onMatchStarted(*game_);
        observerRevision_ = revision_;
        return;
    }
    if (loaded || observerRevision_ != revision_) {
        const bool branch = !loaded && hasPendingBranch();
        observer.onSessionResynced(*game_, branch ? branchEventStart_ : committedEvents_, loaded, branch);
        observerRevision_ = revision_;
        if (branch) clearPendingBranch();
    }
    if (hasUncommittedActions()) {
        observer.onActionsCommitted(*game_);
        markCommitted();
    }
}

void MatchSession::markCommitted()
{
    committedCursor_ = std::max(cursor_, committedCursor_);
    if (cursor_ == committedCursor_) {
        committedEvents_ = game_->events().size();
        clearPendingBranch();
    }
}

}  // namespace codex::session
