#pragma once

#include "core/objective.hpp"

namespace codex {

class CardFactory {
public:
    virtual ~CardFactory() = default;
    virtual CardCatalog createCatalog() const = 0;
};

class StandardCardFactory final : public CardFactory {
public:
    CardCatalog createCatalog() const override;
};

class ObjectiveFactory {
public:
    virtual ~ObjectiveFactory() = default;
    virtual ObjectiveCatalog createCatalog() const = 0;
};

class StandardObjectiveFactory final : public ObjectiveFactory {
public:
    ObjectiveCatalog createCatalog() const override;
};

}  // namespace codex
