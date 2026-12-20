#pragma once

#include "core/objective.hpp"

#include <cstdint>
#include <string>

namespace codex {

inline constexpr int kStandardCatalogVersion = 2;
std::uint64_t catalogFingerprint(const CardCatalog& cards, const ObjectiveCatalog& objectives);
std::string catalogFingerprintHex(const CardCatalog& cards, const ObjectiveCatalog& objectives);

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
