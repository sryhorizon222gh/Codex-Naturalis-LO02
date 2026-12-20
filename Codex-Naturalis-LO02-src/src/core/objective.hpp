#pragma once

#include "core/board.hpp"

namespace codex {

struct ObjectiveScore {
    ObjectiveId id = 0;
    std::string name;
    int matches = 0;
    int points = 0;
    bool isPublic = true;
};

using PatternMatch = std::vector<Coord>;
int maxDisjointMatches(const std::vector<PatternMatch>& matches);

class Objective {
public:
    Objective(ObjectiveId, std::string name, std::string description, int points);
    using Pattern = std::vector<std::pair<Coord, Kingdom>>;
    virtual const Pattern& pattern() const;
    virtual ~Objective() = default;
    Objective(const Objective&) = delete;
    Objective& operator=(const Objective&) = delete;

    ObjectiveId id() const { return id_; }
    const std::string& name() const { return name_; }
    const std::string& description() const { return description_; }
    int pointsPerMatch() const { return pointsPerMatch_; }
    int score(const Board& board, const CardCatalog& catalog) const
    {
        return countMatches(board, catalog) * pointsPerMatch_;
    }
    virtual int countMatches(const Board&, const CardCatalog&) const = 0;
    virtual int countProjected(const Board& board, const CardCatalog& catalog, const ResourceBag&) const
    {
        return countMatches(board, catalog);
    }
    virtual bool matchesCardHint(const PlayableCard&) const = 0;

private:
    ObjectiveId id_;
    std::string name_;
    std::string description_;
    int pointsPerMatch_;
};

class PatternObjective : public Objective {
public:
    const Pattern& pattern() const override { return offsets_; }
    PatternObjective(ObjectiveId, std::string, std::string, int points, Pattern);
    int countMatches(const Board&, const CardCatalog&) const override;

private:
    Pattern offsets_;
};

class DiagonalObjective final : public PatternObjective {
public:
    int countMatches(const Board&, const CardCatalog&) const override;
    DiagonalObjective(ObjectiveId, Kingdom, bool rising);
    bool matchesCardHint(const PlayableCard&) const override;

private:
    Kingdom kingdom_;
};

class LShapedObjective final : public PatternObjective {
public:
    int countMatches(const Board&, const CardCatalog&) const override;
    LShapedObjective(ObjectiveId, Kingdom primary, Kingdom secondary, Coord tip);
    bool matchesCardHint(const PlayableCard&) const override;

private:
    Kingdom primaryKingdom_;
};

class SymbolCountObjective final : public Objective {
public:
    int countProjected(const Board&, const CardCatalog&, const ResourceBag&) const override;
    SymbolCountObjective(ObjectiveId, Symbol, int count, int points = 2);
    int countMatches(const Board&, const CardCatalog&) const override;
    bool matchesCardHint(const PlayableCard&) const override;

private:
    Symbol symbol_;
    int count_;
};

class ObjectSetObjective final : public Objective {
public:
    int countProjected(const Board&, const CardCatalog&, const ResourceBag&) const override;
    ObjectSetObjective(ObjectiveId, std::vector<Symbol>, int points = 3);
    int countMatches(const Board&, const CardCatalog&) const override;
    bool matchesCardHint(const PlayableCard&) const override;

private:
    std::vector<Symbol> symbols_;
};

class ObjectiveCatalog {
public:
    ObjectiveCatalog() = default;
    explicit ObjectiveCatalog(std::vector<std::unique_ptr<Objective>> entries);
    ObjectiveCatalog(ObjectiveCatalog&&) = default;
    ObjectiveCatalog& operator=(ObjectiveCatalog&&) = default;
    void add(std::unique_ptr<Objective> entry);
    const Objective& at(ObjectiveId id) const { return *entries_.at(id); }
    std::vector<ObjectiveId> allIds() const;
    std::size_t size() const { return entries_.size(); }

private:
    std::map<ObjectiveId, std::unique_ptr<Objective>> entries_;
};

}  // namespace codex
