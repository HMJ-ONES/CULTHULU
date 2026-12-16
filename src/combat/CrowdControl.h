#pragma once

#include "core/Events.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <utility>

namespace cultulhu {

class BeliefSystem;
class EventBus;

// Crowd-control effect kinds.
enum class CCType {
    Stun,   // no action, no movement
    Slow,   // movement reduced by slowFactor
    Root,   // no movement, can still act
    Fear,   // unit flees; the AI layer interprets this as a timed effect
    Count
};

// Human-readable name for a CC type (also used as the CCApplied event tag).
const char* ccTypeName(CCType type);

// A single active crowd-control effect on one entity.
struct CCEffect {
    CCType type = CCType::Stun;
    float totalDuration = 0.0f; // seconds at application time
    float remaining = 0.0f;     // seconds left before expiry
    float slowFactor = 0.5f;    // Slow only: movement multiplier (0.2..1.0)
};

// Optional per-victim window shared by all attacking effect trackers.
// The first hard disable runs for its full adjusted duration. Rejected
// attempts never extend the window. Slows retain their own stacking rules.
class HardControlRecovery {
public:
    static constexpr double escapeSeconds = 0.35;
    double readyAt() const { return readyAt_; }

    bool accept(double now, float duration) {
        if (duration <= 0.0f || now < readyAt_) return false;
        readyAt_ = now + duration + escapeSeconds;
        return true;
    }

private:
    double readyAt_ = 0.0;
};

// Tracks timed crowd-control effects per entity id. Stun/Root/Fear
// refresh to the longest remaining duration; stacking Slow multiplies
// the movement factor down to a 0.2 floor.
class ActiveEffects {
public:
    void setVictimBeliefs(std::function<const BeliefSystem*(uint64_t)> resolver) { victimBeliefs_ = std::move(resolver); }
    // Optional victim policy runs after duration modifiers, before any event.
    using HardControlGate = std::function<bool(uint64_t, float)>;
    void setHardControlGate(HardControlGate gate) { hardControlGate_ = std::move(gate); }

    // Apply a CC effect. The base duration is scaled by belief modifiers
    // (combat::ccDuration: Magic shortens foe CC). Publishes CCApplied with
    // tag=ccTypeName, amount=final duration, targetId=entityId.
    bool apply(uint64_t entityId, CCType type, float baseDurationSeconds,
               const BeliefSystem& beliefs, EventBus& bus);

    // Advance all timers by dt seconds, erasing expired effects.
    void tick(double dt);

    bool has(uint64_t id, CCType type) const;
    bool isStunned(uint64_t id) const; // Stun or Fear
    bool isRooted(uint64_t id) const;  // Root or Stun

    // Movement multiplier: 0.0 if stunned/rooted, otherwise the product
    // of active slow factors (1.0 when nothing is slowing the entity).
    float moveMultiplier(uint64_t id) const;

    // Total number of active effects across all entities.
    size_t activeCount() const;

private:
    std::function<const BeliefSystem*(uint64_t)> victimBeliefs_;
    HardControlGate hardControlGate_;
    // entity id -> (cc type index -> effect)
    std::unordered_map<uint64_t, std::unordered_map<int, CCEffect>> fx_;

    const CCEffect* find(uint64_t id, CCType type) const;
};

} // namespace cultulhu
