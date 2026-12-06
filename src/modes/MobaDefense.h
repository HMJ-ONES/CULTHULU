#pragma once

#include "core/RNG.h"
#include "core/Vec3.h"
#include "modes/GameMode.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace cultulhu {

// 5v5 MOBA defense (wave-2 expanded): three-lane-ready map, defensive towers
// per team per lane, and minion wave composition (melee / ranged / siege).
// Each team fields a Great Old One and a base; minion waves march down lanes
// on the enemy base. Lose if your Great Old One falls.
//
// Wave 21 additions:
//   - setupDefaultMap(): bases at (-150,0,0)/(150,0,0); the Great Old One
//     stat block is 5000 HP; 3 lanes (z=-40,0,40) with the mid waypoint
//     bowed outward ((0,0,-55) / (0,0,55) / (0,0,55)).
//   - Backdoor protection: damageBase() does nothing while any tower of the
//     defending team is still alive — the GOO is only killable once its
//     team's towers are down.
//   - Players fight: Match feeds player positions via setPlayerTargets();
//     minions and towers target the nearest enemy (players included), and
//     player melee damage to structures/minions goes through
//     playerHitStructures()/playerHitMinions(). Enemy damage to players is
//     reported back via the player-damage hook so Match owns deaths/KDA.
//   - Minion cap: waves are skipped while a team fields more than 48 live
//     minions (keeps the host sim light).
class MobaDefense : public GameMode {
public:
    // A match player, as seen by minions and towers. Match populates this
    // each tick via setPlayerTargets().
    struct PlayerTarget {
        uint64_t id = 0;
        int team = 0;
        Vec3 pos;
        float hp = 100.0f;
        bool alive = true;
    };
    // Wave 33: MOBA relic pickups — the SAME named artifacts players find
    // in free-roam (generateRelicName pool). Wave 34: tiered and hard to
    // get. Tier 1 (invoke 10+): side jungle, walk-over claim. Tier 2
    // (invoke 20+): mid jungle, 4s channel to claim. Tier 3 (invoke 30,
    // late-game): center, manifests at 10:00 with a global announcement,
    // 6s channel. Leaving the radius cancels the channel.
    struct RelicPickup {
        Vec3 pos;
        std::string name;
        float amplifier = 0.2f;
        int tier = 1;                 // 1, 2, or 3
        uint64_t claimedBy = 0;       // player id, 0 = unclaimed
        double spawnTime = 0.0;       // match seconds when it manifests
        bool announced = false;
        uint64_t channelBy = 0;       // player currently channeling
        double channelT = 0.0;        // channel progress seconds
        int channelTeam = 0;          // micro-dev (2026-10-13): channeler's
                                     // team, so the interrupt event can name
                                     // it after they die/walk off.
    };
    static constexpr int kTier1Level = 10;
    static constexpr int kTier2Level = 20;
    static constexpr int kTier3Level = 30;
    // 2 PM build (2026-10-14): was protected — Match needs it for relic
    // steering (hold inside the claim circle to channel). Mirrors
    // free-roam.
    static constexpr float kRelicClaimRadius = 6.0f;
    struct Minion {
        uint64_t id = 0;
        int team = 0;
        int lane = 0;
        size_t step = 0;      // waypoints consumed along the path
        Vec3 pos;
        std::string kind;     // "melee" | "ranged" | "siege" | "summoned"
        float hp = 100.0f;
        float maxHp = 100.0f;
        float dps = 8.0f;
        float range = 4.0f;
        float speed = 3.0f;
        // Wave 40: kit summons — fight for their summoner, then fade.
        bool summoned = false;
        double lifeTimer = 0.0; // seconds remaining; <=0 = permanent
    };

    struct Tower {
        int team = -1;
        int lane = 0;
        Vec3 pos;
        float hp = 250.0f;
        float maxHp = 250.0f;
        float range = 12.0f;
        float dps = 18.0f;
        bool alive() const { return hp > 0.0f; }
    };

    static constexpr double WAVE_INTERVAL = 30.0; // seconds between waves
    static constexpr float BASE_DPS_TO_STRUCTURE = 15.0f;
    static constexpr int TOWERS_PER_TEAM_PER_LANE = 2;
    static constexpr float GOO_MAX_HP = 1500.0f; // Great Old One stat block
    static constexpr int MINION_CAP_PER_TEAM = 48; // light budget: skip waves above this
    static constexpr double TIME_LIMIT = 1200.0; // 20 min; then GOO-HP fraction decides

    MobaDefense(EventBus& bus, GameClock& clock, RNG& rng);

    void addLane(const std::vector<Vec3>& waypoints);
    // Register a team's base: position, structure HP, and its Great Old One.
    void setBase(int team, Vec3 pos, float hp);
    // Wave 21: standard 5v5 map (see class comment).
    void setupDefaultMap();

    void spawnWave(int team, int lane); // also called automatically on timer
    void update(double dt) override;
    bool isOver() const override;
    int winner() const override;

    size_t minionCount() const { return minions_.size(); }
    size_t laneCount() const { return lanes_.size(); }
    // Wave 40: kit summons — spawn `count` allied fighters at pos that
    // brawl for `lifeSec` seconds, then fade. They hold near their
    // summoning point instead of marching lanes.
    void spawnSummon(int team, Vec3 pos, int lane, int count, double lifeSec);
    size_t towerCount() const { return towers_.size(); }
    float baseHp(int team) const;
    Vec3 basePos(int team) const { return bases_[team].pos; }
    float towerHp(int team, int lane, int idx) const;
    Vec3 towerPos(int team, int lane, int idx) const;
    const std::vector<Minion>& minions() const { return minions_; }
    // Non-const for tests / scripting that need to set up exact scenarios.
    std::vector<Minion>& minions() { return minions_; }
    // Wave 33: relic pickups (for status display and Match sync).
    const std::vector<RelicPickup>& relics() const { return relics_; }

    // --- Wave 21 player hooks (called by Match) ---
    // Refresh the player list minions/towers can target. The vector is
    // copied (10 players max; no per-frame allocation on the caller's side).
    void setPlayerTargets(const std::vector<PlayerTarget>& targets);
    // (targetPlayerId, damage, attackerEntityId). The match applies the
    // damage and resolves deaths (PlayerKilled / KDA stay in Match).
    void setPlayerDamageHook(
        std::function<void(uint64_t, float, uint64_t)> hook);
    // Player melee vs minions / towers / enemy base (GOO). attackerId is the
    // player id — it becomes GreatOldOneSlain.sourceId (Godslayer).
    void playerHitMinions(int attackerTeam, Vec3 pos, float range, float dmg);
    // Wave 34: variant reporting the victim's id when the hit kills, for
    // XP credit. Returns 0 when nothing dies.
    uint64_t playerHitMinionsCredit(int attackerTeam, Vec3 pos, float range,
                                    float dmg);
    // Wave 34: returns true when the hit destroys a tower (XP credit).
    bool playerHitStructuresCredit(int attackerTeam, Vec3 pos, float range,
                                   float dmg, uint64_t attackerId);
    void playerHitStructures(int attackerTeam, Vec3 pos, float range,
                             float dmg, uint64_t attackerId);
    // Total HP of live enemy towers of team `defender` within range of pos
    // (lets Match decide whether a swing actually hit something).
    float enemyTowerHpNear(int attackerTeam, Vec3 pos, float range) const;
    // Team-aware point along a lane's path (fraction 0..1 from that team's
    // own base): bot marching target.
    Vec3 lanePoint(int team, int lane, float fraction) const;
    // Number of live minions fielded by one team (for the wave cap).
    int liveMinionCount(int team) const;
    bool teamTowerAlive(int team) const;
    // Backdoor protection (wave 22): the GOO can be damaged once ANY one
    // lane has both its towers down — no need to raze all six.
    bool laneOpenFor(int team) const;
    // Both towers in (team, lane) down. Vacuously true before towers exist.
    bool laneTowersDown(int team, int lane) const;
    int aliveTowerCount(int team) const;
    // Nearest live enemy tower within range of pos (for bot sieging).
    bool nearestEnemyTowerPos(int team, Vec3 pos, float range,
                              Vec3& out) const;
    // Team-oriented lane fraction (0 = own base, 1 = enemy base) of the
    // point on the lane nearest to pos (for bot marching/escorting).
    float laneFraction(int team, int lane, Vec3 pos) const;
    double elapsed() const { return elapsed_; }
    // Micro-dev (2026-10-12): seconds until the next minion wave
    // (0..WAVE_INTERVAL). Waves tick every WAVE_INTERVAL seconds and are
    // skipped per team above the minion cap; surfaced in `match status`
    // so a player can time lane pushes.
    double nextWaveIn() const { return WAVE_INTERVAL - waveTimer_; }

protected:
    struct Base {
        int team = -1;
        Vec3 pos;
        float hp = 2000.0f;
        float maxHp = 2000.0f;
        bool gooAlive = true;
        bool set = false;
    };

    std::vector<std::vector<Vec3>> lanes_;
    std::vector<Minion> minions_;
    std::vector<Tower> towers_;
    Base bases_[2];
    RNG& rng_;
    double waveTimer_ = 0.0;
    double elapsed_ = 0.0;
    uint64_t nextMinionId_ = 1;
    uint64_t waveNumber_ = 0;
    bool towersBuilt_ = false;
    // Wave 21: players in the match, refreshed each tick by Match.
    std::vector<PlayerTarget> playerTargets_;
    std::function<void(uint64_t, float, uint64_t)> playerDamageHook_;
    // Wave 33: relic pickups on the map.
    std::vector<RelicPickup> relics_;
    // Tower entity ids for the damage hook (stable per tower index).
    static constexpr uint64_t kTowerIdBase = 5000;

    void ensureTowers();
    Vec3 pointAtFraction(int lane, float f) const;
    Vec3 pathTarget(const Minion& m) const; // next waypoint (team-aware)
    bool pathComplete(const Minion& m) const;
    void damageBase(int team, float dmg, uint64_t attackerId = 0);
    // Micro-dev (2026-10-12): towers fell silently — no console callout,
    // no match-log line. Publishes EventType::TowerDestroyed for a tower
    // whose hp just crossed zero; callers guard the crossing so each
    // tower reports exactly once.
    void publishTowerDown(const Tower& t, uint64_t killerId);
    // Micro-dev (2026-10-13): "tower under attack" warning — a tower took
    // its first scratch. Publishes EventType::TowerUnderAttack once when a
    // pristine tower is hit (towers never heal, so pre-hit hp == maxHp
    // identifies the first hit by construction); the killing blow skips the
    // warning and goes straight to publishTowerDown.
    void damageTower(Tower& t, float dmg, uint64_t attackerId);
    Minion makeMinion(int team, int lane, const std::string& kind, Vec3 pos,
                      float empower = 1.0f);
};

} // namespace cultulhu
