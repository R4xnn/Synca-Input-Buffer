
// Synca engine: level memory, level node bookkeeping, ghost mode helpers.
// (split out of main.cpp; shared types and declarations are in engine.hpp)

#include "engine.hpp"
#include <Geode/utils/file.hpp>
#include <sstream>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace synca {

    int sliceOf(PlayerObject* p) {
        return static_cast<int>(std::floor(p->getPosition().x / SLICE));
    }

    // A spot plus its two neighbours: the same gap is never hit at exactly the same x.
    Spot spotAround(int slice) {
        Spot sum;
        for (int s = slice - 1; s <= slice + 1; ++s) {
            auto it = memory.find(s);
            if (it == memory.end()) {
                continue;
            }
            sum.ok += it->second.ok;
            sum.bad += it->second.bad;
            sum.deaths += it->second.deaths;
            sum.delaySum += it->second.delaySum;
        }
        return sum;
    }

    asp::fs::Path memoryFile() {
        // v2.37: slices keyed by the real position.
        // v2.75: _v3, a fresh start after the prediction fixes.
        return Mod::get()->getSaveDir() / "memory" / (memoryKey + "_v3.txt");
    }

    size_t memorySpots() {
        return memory.size();
    }

    void saveMemory() {
        if (!memoryDirty || memoryKey.empty()) {
            return;
        }

        auto path = memoryFile();

        auto directoryResult = geode::utils::file::createDirectoryAll(
            path.parent_path()
        );

        if (!directoryResult) {
            return;
        }

        std::ostringstream out;

        for (auto const& [slice, spot] : memory) {
            out << slice << ' '
                << spot.ok << ' '
                << spot.bad << ' '
                << spot.deaths << ' '
                << spot.delaySum << ' '
                << spot.last << '\n';
        }

        auto writeResult = geode::utils::file::writeStringSafe(
            path,
            out.str()
        );

        if (writeResult) {
            memoryDirty = false;
        }
    }

    void loadMemory(GJGameLevel* level) {
        bandsPausedByHand = false;
        frontierBest = 0.f;
        memory.clear();
        memoryDirty = false;
        memoryUpdates = 0;
        pending.active = false;
        memoryKey.clear();

        if (!level) {
            return;
        }

        int id = level->m_levelID.value();

        if (id > 0) {
            memoryKey = fmt::format("level_{}", id);
        }
        else {
            std::string name = level->m_levelName;

            for (auto& c : name) {
                if (!std::isalnum(static_cast<unsigned char>(c))) {
                    c = '_';
                }
            }

            memoryKey = "local_" + name;
        }

        auto readResult = geode::utils::file::readString(memoryFile());

        if (!readResult) {
            return;
        }

        std::istringstream in(readResult.unwrap());
        std::string line;

        // Lines may have a 6th number (last working delay).
        // Older files have 5 numbers.
        while (std::getline(in, line)) {
            std::istringstream fields(line);

            int slice;
            Spot spot;

            if (!(fields >> slice
                         >> spot.ok
                         >> spot.bad
                         >> spot.deaths
                         >> spot.delaySum)) {
                continue;
            }

            fields >> spot.last;
            memory[slice] = spot;
        }

        if (!memory.empty()) {
            say("memory: {} spots learned on this level", memory.size());
        }
    }

    void memoryChanged() {
        memoryDirty = true;

        if (++memoryUpdates % 10 == 0) {
            saveMemory();
        }
    }

    void creditPending() {
        if (!pending.active) {
            return;
        }

        pending.active = false;

        if (pending.delay > 0) {
            auto& spot = memory[pending.slice];

            auto delay = static_cast<uint32_t>(
                std::lround(pending.delay / stepScale())
            );

            ++spot.ok;
            spot.delaySum += delay;
            spot.last = delay;

            if (spot.bad > 0) {
                --spot.bad;
            }

            memoryChanged();
        }
    }

    // Called for every decision: remembers it until it can be scored.
    void memoryNote(PlayerObject* p1, int delay) {
        if (g_p2.active) return;

        if (!buf.learn || memoryKey.empty()) {
            return;
        }

        if (pending.active && tickCount - pending.tick >= st(30)) {
            creditPending();
        }

        pending = { true, sliceOf(p1), tickCount, delay, false };
    }

    void memoryTick() {
        if (pending.active && tickCount - pending.tick >= st(OUTCOME_TICKS)) {
            creditPending();
        }
    }

    void memoryDeath() {
        if (!pending.active) {
            return;
        }

        pending.active = false;

        auto& spot = memory[pending.slice];

        ++spot.deaths;

        if (pending.delay > 0) {
            ++spot.bad;
        }

        if (pending.skipped) {
            int worst = pending.slice;

            for (int s = pending.slice - 1; s <= pending.slice + 1; ++s) {
                auto it = memory.find(s);

                if (it != memory.end() &&
                    it->second.bad > memory[worst].bad) {
                    worst = s;
                }
            }

            if (memory[worst].bad > 0) {
                --memory[worst].bad;
            }

            if (!memorySaysSkip(pending.slice)) {
                say("memory: died with the input left alone, saves will be tried here again");
            }
        }

        memoryChanged();
    }

    // Saves made here keep ending in deaths: the ghost is wrong at this spot, leave it alone.
    bool memorySaysSkip(int slice) {
        if (g_p2.active) return false;

        if (!buf.learn) {
            return false;
        }

        auto spot = spotAround(slice);

        return spot.bad >= 2 && spot.bad > spot.ok;
    }

    // The delay that has worked here before, or 0.
    int memoryDelay(int slice) {
        if (g_p2.active) return 0;

        if (!buf.learn) {
            return 0;
        }

        for (int sl : { slice, slice - 1, slice + 1 }) {
            auto it = memory.find(sl);

            if (it != memory.end() && it->second.last > 0) {
                return st(static_cast<int>(it->second.last));
            }
        }

        auto spot = spotAround(slice);

        if (spot.ok < 2) {
            return 0;
        }

        return st(static_cast<int>(
            std::lround(static_cast<double>(spot.delaySum) / spot.ok)
        ));
    }

    // The x of the spot where level memory has seen you die most (3+ deaths).
    float memoryHardestX() {
        uint32_t most = 0;
        int slice = 0;

        for (auto const& [sliceIndex, spot] : memory) {
            if (spot.deaths > most) {
                most = spot.deaths;
                slice = sliceIndex;
            }
        }

        return most >= 3
            ? static_cast<float>(slice) * SLICE
            : -1.f;
    }

    bool memoryRisky(int slice) {
        auto spot = spotAround(slice);
        return spot.deaths >= 3;
    }

    void snapshotObject(GameObject* object) {
        if (!object || buf.simUsed.contains(object)) {
            return;
        }

        buf.simUsed.insert(object);

        ObjSnapshot s {
            object,
            object->m_isActivated,
            nullptr,
            false,
            false,
            false
        };

        if (auto* effect = typeinfo_cast<EffectGameObject*>(object)) {
            s.effect = effect;
            s.activated = effect->m_activated;
            s.byP1 = effect->m_activatedByPlayer1;
            s.byP2 = effect->m_activatedByPlayer2;
        }

        buf.snapshots.push_back(s);
    }

    void markLevelNodes(PlayLayer* layer) {
        levelMarks.clear();

        auto add = [](CCNode* n) {
            if (n) {
                levelMarks.push_back({ n, n->getChildrenCount() });
            }
        };

        add(layer);
        add(layer->m_objectLayer);

        if (layer->m_aboveShaderObjectLayer != layer->m_objectLayer) {
            add(layer->m_aboveShaderObjectLayer);
        }

        if (layer->m_objectLayer && layer->m_objectLayer->getChildren()) {
            for (auto* child : CCArrayExt<CCNode*>(layer->m_objectLayer->getChildren())) {
                add(child);
            }
        }
    }

    void sweepLevelNodes() {
        for (auto const& m : levelMarks) {
            auto* kids = m.node->getChildren();

            while (kids && kids->count() > m.count) {
                m.node->removeChild(
                    static_cast<CCNode*>(kids->lastObject()),
                    true
                );
            }
        }

        levelMarks.clear();
    }

    void restoreObjects() {
        sweepLevelNodes();

        for (auto const& s : buf.snapshots) {
            s.object->m_isActivated = s.isActivated;

            if (s.effect) {
                s.effect->m_activated = s.activated;
                s.effect->m_activatedByPlayer1 = s.byP1;
                s.effect->m_activatedByPlayer2 = s.byP2;
            }
        }

        buf.snapshots.clear();
        buf.simUsed.clear();
        buf.orbsUsed.clear();
        buf.simDisabled.clear();
    }

    void advanceGhost(PlayerObject* ghost, float dt) {
        ghost->update(dt);
        ghost->updateRotation(dt);
    }

    void checkGhost(PlayLayer* layer, PlayerObject* ghost, float dt) {
        ghost->m_collisionLogTop->removeAllObjects();
        ghost->m_collisionLogBottom->removeAllObjects();
        ghost->m_collisionLogLeft->removeAllObjects();
        ghost->m_collisionLogRight->removeAllObjects();

        layer->checkCollisions(ghost, dt, false);
    }

    // The ghost goes through a mode portal the way the player would (no effects).
    void setGhostMode(PlayerObject* ghost, GameObjectType type) {
        using T = GameObjectType;

        bool now =
            (type == T::ShipPortal && ghost->m_isShip) ||
            (type == T::BallPortal && ghost->m_isBall) ||
            (type == T::UfoPortal && ghost->m_isBird) ||
            (type == T::WavePortal && ghost->m_isDart) ||
            (type == T::RobotPortal && ghost->m_isRobot) ||
            (type == T::SpiderPortal && ghost->m_isSpider) ||
            (type == T::SwingPortal && ghost->m_isSwing) ||
            (type == T::CubePortal &&
                !ghost->m_isShip &&
                !ghost->m_isBall &&
                !ghost->m_isBird &&
                !ghost->m_isDart &&
                !ghost->m_isRobot &&
                !ghost->m_isSpider &&
                !ghost->m_isSwing);

        if (now) {
            return;
        }

        buf.ghostSwitched = true;

        if (ghost->m_isShip) ghost->toggleFlyMode(false, true);
        if (ghost->m_isBall) ghost->toggleRollMode(false, true);
        if (ghost->m_isBird) ghost->toggleBirdMode(false, true);
        if (ghost->m_isDart) ghost->toggleDartMode(false, true);
        if (ghost->m_isRobot) ghost->toggleRobotMode(false, true);
        if (ghost->m_isSpider) ghost->toggleSpiderMode(false, true);
        if (ghost->m_isSwing) ghost->toggleSwingMode(false, true);

        switch (type) {
            case T::ShipPortal: ghost->toggleFlyMode(true, true); break;
            case T::BallPortal: ghost->toggleRollMode(true, true); break;
            case T::UfoPortal: ghost->toggleBirdMode(true, true); break;
            case T::WavePortal: ghost->toggleDartMode(true, true); break;
            case T::RobotPortal: ghost->toggleRobotMode(true, true); break;
            case T::SpiderPortal: ghost->toggleSpiderMode(true, true); break;
            case T::SwingPortal: ghost->toggleSwingMode(true, true); break;
            default: break;
        }
    }

    bool isFlying(PlayerObject* player) {
        return player->m_isDart ||
               player->m_isBird ||
               player->m_isSwing ||
               player->m_isShip;
    }

    // Orb auto-clicks last one ghost update, then let go (unless the test itself is holding).
    void releaseAutoClicks() {
        if (buf.auto1) {
            if (!buf.held1 && buf.ghost1) {
                buf.ghost1->releaseButton(PlayerButton::Jump);
            }

            buf.auto1 = false;
        }

        if (buf.auto2) {
            if (!buf.held2 && buf.ghost2) {
                buf.ghost2->releaseButton(PlayerButton::Jump);
            }

            buf.auto2 = false;
        }
    }

} // namespace synca
