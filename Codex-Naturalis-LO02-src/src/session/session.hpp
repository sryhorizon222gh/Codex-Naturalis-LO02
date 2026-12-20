#pragma once

#include "expansions/expansion.hpp"

#include <map>

namespace codex::session {

bool isValidAiSeatType(std::string_view type);

class SessionObserver {
public:
    virtual ~SessionObserver() = default;
    virtual void onMatchStarted(const Game& game) = 0;
    virtual void onSessionResynced(const Game& game, std::size_t committedEvents,
                                   bool loaded, bool branched) = 0;
    virtual void onActionsCommitted(const Game& game) = 0;
};

struct MatchConfig {
    RuleConfig rules{};
    expansions::ExpansionId expansion = expansions::ExpansionId::Standard;
    bool undoAllowed = true;
    std::map<std::size_t, std::string> aiSeats{};
};

class MatchCommand {
public:
    virtual ~MatchCommand() = default;
    virtual ActionResult execute(Game&) const = 0;
    virtual std::string describe(const std::vector<PlayerConfig>& players) const = 0;
    virtual std::optional<std::size_t> seat() const { return std::nullopt; }
    virtual bool isRival() const { return false; }
    virtual std::unique_ptr<MatchCommand> clone() const = 0;
    virtual std::string serialize() const = 0;
};

class ChooseStarterCommand final : public MatchCommand {
public:
    ChooseStarterCommand(std::size_t seat, CardSide side)
        : seat_(seat), side_(side) {}
    std::optional<std::size_t> seat() const override { return seat_; }
    ActionResult execute(Game& game) const override { return game.chooseStarterSide(seat_, side_); }
    std::string describe(const std::vector<PlayerConfig>& players) const override;
    std::string serialize() const override;
    std::unique_ptr<MatchCommand> clone() const override { return std::make_unique<ChooseStarterCommand>(*this); }

private:
    std::size_t seat_;
    CardSide side_;
};

class ChooseObjectiveCommand final : public MatchCommand {
public:
    ChooseObjectiveCommand(std::size_t seat, std::size_t choiceIndex)
        : seat_(seat), choiceIndex_(choiceIndex) {}
    std::optional<std::size_t> seat() const override { return seat_; }
    ActionResult execute(Game& game) const override { return game.chooseSecretObjective(seat_, choiceIndex_); }
    std::string describe(const std::vector<PlayerConfig>& players) const override;
    std::string serialize() const override;
    std::unique_ptr<MatchCommand> clone() const override { return std::make_unique<ChooseObjectiveCommand>(*this); }

private:
    std::size_t seat_;
    std::size_t choiceIndex_;
};

class PlaceCardCommand final : public MatchCommand {
public:
    PlaceCardCommand(std::size_t seat, CardId card, CardSide side, Coord where)
        : seat_(seat), card_(card), side_(side), where_(where) {}
    std::optional<std::size_t> seat() const override { return seat_; }
    ActionResult execute(Game& game) const override { return game.place(seat_, card_, side_, where_); }
    std::string describe(const std::vector<PlayerConfig>& players) const override;
    std::string serialize() const override;
    std::unique_ptr<MatchCommand> clone() const override { return std::make_unique<PlaceCardCommand>(*this); }

private:
    std::size_t seat_;
    CardId card_;
    CardSide side_;
    Coord where_;
};

class DrawCardCommand final : public MatchCommand {
public:
    DrawCardCommand(std::size_t seat, DrawSource source)
        : seat_(seat), source_(source) {}
    std::optional<std::size_t> seat() const override { return seat_; }
    ActionResult execute(Game& game) const override { return game.draw(seat_, source_); }
    std::string describe(const std::vector<PlayerConfig>& players) const override;
    std::string serialize() const override;
    std::unique_ptr<MatchCommand> clone() const override { return std::make_unique<DrawCardCommand>(*this); }

private:
    std::size_t seat_;
    DrawSource source_;
};

class RestCommand final : public MatchCommand {
public:
    explicit RestCommand(std::size_t seat)
        : seat_(seat) {}
    std::optional<std::size_t> seat() const override { return seat_; }
    ActionResult execute(Game& game) const override { return game.rest(seat_); }
    std::string describe(const std::vector<PlayerConfig>& players) const override;
    std::string serialize() const override;
    std::unique_ptr<MatchCommand> clone() const override { return std::make_unique<RestCommand>(*this); }

private:
    std::size_t seat_;
};

class RivalTurnCommand final : public MatchCommand {
public:
    RivalTurnCommand() = default;
    ActionResult execute(Game& game) const override { return game.playRival(); }
    std::string describe(const std::vector<PlayerConfig>& players) const override;
    std::string serialize() const override;
    std::unique_ptr<MatchCommand> clone() const override { return std::make_unique<RivalTurnCommand>(*this); }
    bool isRival() const override { return true; }
};

inline constexpr int kMatchRecordVersion = 2;

struct MatchRecord {
    int version = kMatchRecordVersion;
    int catalogVersion = kStandardCatalogVersion;
    std::string catalogFingerprint;
    MatchConfig config{};
    std::vector<PlayerConfig> players;
    std::uint32_t seed = 0;
    std::vector<std::unique_ptr<MatchCommand>> actions;
    std::size_t cursor = 0;
    std::size_t committedCursor = 0;
};

struct RecordParseResult {
    std::optional<MatchRecord> record;
    std::string error;
};

std::string serializeRecord(const MatchRecord& record);
RecordParseResult deserializeRecord(std::string_view text);
struct SessionLoadResult;

class MatchSession {
public:
    MatchSession(std::vector<PlayerConfig> players, std::uint32_t seed, MatchConfig config = {});
    MatchSession(MatchSession&&) noexcept = default;
    MatchSession& operator=(MatchSession&&) noexcept = default;
    MatchSession clone() const;
    static SessionLoadResult fromRecord(MatchRecord record);
    ActionResult execute(std::unique_ptr<MatchCommand> command);
    ActionResult chooseStarterSide(std::size_t seat, CardSide side)
    {
        return execute(std::make_unique<ChooseStarterCommand>(seat, side));
    }
    ActionResult chooseSecretObjective(std::size_t seat, std::size_t choiceIndex)
    {
        return execute(std::make_unique<ChooseObjectiveCommand>(seat, choiceIndex));
    }
    ActionResult place(std::size_t seat, CardId card, CardSide side, Coord where)
    {
        return execute(std::make_unique<PlaceCardCommand>(seat, card, side, where));
    }
    ActionResult draw(std::size_t seat, DrawSource source)
    {
        return execute(std::make_unique<DrawCardCommand>(seat, source));
    }
    ActionResult rest(std::size_t seat)
    {
        return execute(std::make_unique<RestCommand>(seat));
    }
    ActionResult playRival()
    {
        return execute(std::make_unique<RivalTurnCommand>());
    }

    bool canUndo() const;
    bool canRedo() const;
    bool undo();
    bool redo();
    bool resumeResponses();
    bool seek(std::size_t target);
    void markCommitted();
    void sync(SessionObserver& observer, bool fresh = false, bool loaded = false);

    const Game& game() const { return *game_; }
    const MatchConfig& config() const { return config_; }
    const std::vector<PlayerConfig>& players() const { return players_; }
    std::uint32_t seed() const { return seed_; }
    std::size_t cursor() const { return cursor_; }
    std::size_t actionCount() const { return actions_.size(); }
    std::size_t committedCursor() const { return committedCursor_; }
    std::size_t committedEventCount() const { return committedEvents_; }
    bool hasPendingBranch() const { return branchEventStart_ < committedEvents_; }
    std::size_t branchEventStart() const { return branchEventStart_; }
    void clearPendingBranch() { branchEventStart_ = committedEvents_; }
    bool hasUncommittedActions() const { return cursor_ > committedCursor_; }
    bool undoAllowed() const { return config_.undoAllowed; }
    const MatchCommand& actionAt(std::size_t i) const { return *actions_.at(i); }
    std::size_t revision() const { return revision_; }
    MatchRecord toRecord() const;

private:
    std::optional<std::size_t> undoTarget() const;
    std::size_t afterResponses(std::size_t target) const;
    bool automatic(const MatchCommand&) const;
    void rebuild(std::size_t target);
    MatchConfig config_;
    std::vector<PlayerConfig> players_;
    std::uint32_t seed_;
    std::unique_ptr<Game> game_;
    std::vector<std::unique_ptr<MatchCommand>> actions_;
    // Session-local navigation stops. The v2 record stores commands and the current cursor.
    std::vector<std::size_t> redoStops_;
    std::size_t observerRevision_ = 0;
    std::size_t branchEventStart_ = 0;
    std::size_t cursor_ = 0, committedCursor_ = 0, committedEvents_ = 0, revision_ = 0;
};

struct SessionLoadResult {
    std::optional<MatchSession> session;
    std::string error;
};

}  // namespace codex::session
