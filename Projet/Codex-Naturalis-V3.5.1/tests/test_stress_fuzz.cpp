#include "fixtures.hpp"
#include "ai/controller.hpp"
#include "core/validator.hpp"

using namespace codex;
using namespace codex::ai;
using namespace codex::session;

namespace {

void replay(const MatchSession& original)
{
    auto parsed = deserializeRecord(serializeRecord(original.toRecord()));
    CHECK(parsed.record);
    auto loaded = MatchSession::fromRecord(std::move(*parsed.record));
    CHECK(loaded.session);
    auto& match = *loaded.session;
    const auto end = match.actionCount();
    CHECK(end == original.actionCount());
    for (auto target : {std::size_t{0}, end / 2, end}) {
        CHECK(match.seek(target));
        CHECK(match.cursor() == target);
        CHECK(GameStateValidator::validate(match.game()));
        if (target == end / 2) {
            CHECK(match.undo());
            CHECK(GameStateValidator::validate(match.game()));
            CHECK(match.redo());
            CHECK(GameStateValidator::validate(match.game()));
        }
    }
    const auto& expected = original.game().result().value();
    const auto& actual = match.game().result().value();
    CHECK(expected.winners == actual.winners);
    CHECK(expected.rows.size() == actual.rows.size());
    for (std::size_t i = 0; i < expected.rows.size(); ++i)
        CHECK(expected.rows[i].total() == actual.rows[i].total());
}

}  // namespace

TEST(stress_fuzz, seeded_matches)
{
    for (int i = 0; i < 60; ++i) {
        const int n = 1 + i % 4;
        const int batch = i / 4;
        MatchConfig config;
        if (batch % 2) config.expansion = expansions::ExpansionId::Chronicles;
        config.rules.drawOnFinalRound = batch % 4 < 2;
        config.rules.rivalDifficulty = static_cast<RivalDifficulty>(batch % 3);
        if (batch >= 2) config.rules.triggerScore = 5 + batch % 5;
        MatchSession match(test::players(n), 101 + i, config);
        std::vector<std::unique_ptr<PlayerController>> bots;
        for (int seat = 0; seat < n; ++seat) {
            auto type = static_cast<AIType>((seat + batch) % 3);
            if (n == 1) type = batch % 2 ? AIType::Random : AIType::Heuristic;
            bots.push_back(makeAI(type, 300 + i + seat));
        }
        CHECK(runAutomatedMatch(match, bots, 2000, batch < 2) > 0);
        CHECK(match.game().result());
        CHECK(GameStateValidator::validate(match.game()));
        if (batch < 2) replay(match);
    }
}

#ifdef CODEX_EXTENDED_TESTS
TEST(stress_fuzz, release_matrix)
{
    for (int i = 0; i < 1000; ++i) {
        const int n = 1 + i % 4;
        MatchConfig config;
        if (i / 4 % 2) config.expansion = expansions::ExpansionId::Chronicles;
        config.rules.rivalDifficulty = static_cast<RivalDifficulty>(i / 8 % 3);
        MatchSession match(test::players(n), 34000 + i, config);
        std::vector<std::unique_ptr<PlayerController>> bots;
        for (int seat = 0; seat < n; ++seat)
            bots.push_back(makeAI(static_cast<AIType>((i / 24 + seat) % 3), 34000 + i + seat));
        CHECK(runAutomatedMatch(match, bots, 2000, true) > 0);
        CHECK(match.game().result());
        if (i % 37 == 0) replay(match);
    }
}
#endif
