#pragma once

#include "ai/controller.hpp"
#include "console/match_store.hpp"
#include "session/session.hpp"
#include "achievements/tracker.hpp"
#include "console/profile_store.hpp"
#include "console/console.hpp"

#include <functional>

namespace codex::console_detail {

using achievements::AchievementProfile;
using achievements::AchievementTracker;
using achievements::ProfileStore;
using achievements::StandardAchievementFactory;
using achievements::UnlockNotice;

enum class Navigation { Menu, Quit };

using session::MatchSession;
enum class CommandResult { Unknown, Stay, Changed };

AchievementProfile loadProfile(std::ostream& output, ProfileStore*& activeStore, ProfileStore& fallbackStore);

class AchievementSessionAdapter final : public session::SessionObserver {
public:
    using Notify = std::function<void(const std::vector<UnlockNotice>&)>;
    AchievementSessionAdapter(AchievementTracker& tracker, Notify notify)
        : tracker_(tracker), notify_(std::move(notify)) {}
    void onMatchStarted(const Game& game) override;
    void onSessionResynced(const Game& game, std::size_t committed, bool loaded, bool branched) override;
    void onActionsCommitted(const Game& game) override;

private:
    AchievementTracker& tracker_;
    Notify notify_;
};

struct SetupSeats {
    std::vector<PlayerConfig> players;
    std::map<std::size_t, std::string> aiSeats;
};

class Console {
public:
    Console(std::istream& input, std::ostream& output, ProfileStore& store, AchievementProfile profile,
            session::MatchStore& matches, ConsoleConfig config)
        : in(input), out(output), store_(store),
          tracker_(StandardAchievementFactory{}.createCatalog(), std::move(profile)),
          observer_(tracker_, [this](const auto& notices) { announce(notices); }),
          defaults_(config), matchStore_(matches) {}
    void flush();
    void menu(std::uint32_t& seed);

private:
    std::string read(const std::string& prompt);
    bool common(const std::string& line);
    SetupSeats players(int count, std::string_view rivalName = "Tybor");
    void play(MatchSession match, bool loaded);
    void place(MatchSession& match);
    bool draw(MatchSession& match);
    void setup(MatchSession& match);
    void wait(const std::string& prompt);

    void playAiTurn(MatchSession& match, bool recordNotes);
    void showMatchRules(const MatchSession& match, bool loaded);
    void postGame(MatchSession& match);
    void announce(const std::vector<UnlockNotice>& notices);
    void rulesCommand(const std::string& line);
    bool askUndoConsent(const SetupSeats& seats);
    void showSaves();
    void save(const MatchSession& match, const std::string& name);
    std::optional<MatchSession> loadSession(std::string_view name);
    void replaySession(std::string_view title, MatchSession viewer);
    CommandResult sessionCommand(const std::string& line, MatchSession* match);

    std::istream& in;
    std::ostream& out;
    ProfileStore& store_;
    AchievementTracker tracker_;
    AchievementSessionAdapter observer_;
    ConsoleConfig defaults_;
    session::MatchStore& matchStore_;
    std::map<std::size_t, std::unique_ptr<ai::PlayerController>> aiControllers_;
    std::optional<MatchSession> pendingLoad;
    std::vector<std::string> soloNotes_;
    bool saveWarned_ = false;
};

}  // namespace codex::console_detail
