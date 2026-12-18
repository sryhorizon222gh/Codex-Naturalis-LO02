#include "core/player.hpp"

#include <algorithm>
#include <stdexcept>

namespace codex {

Player::Player(PlayerConfig config, CardId starter)
    : name_(std::move(config.name)), color_(config.color), starterCard_(starter)
{
}

bool Player::hasCardInHand(CardId id) const
{
    return std::find(hand_.begin(), hand_.end(), id) != hand_.end();
}

void Player::setSecretObjective(ObjectiveId id)
{
    const auto& ids = offeredObjectives_;
    if (secretObjective_ || std::find(ids.begin(), ids.end(), id) == ids.end()) {
        throw std::invalid_argument("Invalid objective choice.");
    }
    secretObjective_ = id;
}

void Player::addToHand(CardId id)
{
    if (hand_.size() >= RuleConfig::kHandSize || hasCardInHand(id)) {
        throw std::logic_error("Full hand or duplicate card.");
    }
    hand_.push_back(id);
}

bool Player::removeFromHand(CardId id)
{
    const auto it = std::find(hand_.begin(), hand_.end(), id);
    if (it == hand_.end()) return false;
    hand_.erase(it);
    return true;
}

}  // namespace codex
