
#pragma once
// engine.hpp: the types, constants, shared variables and function declarations of the Synca engine.
// The engine itself lives in engine_*.cpp (one file per area); the Geode hooks live in hooks_*.cpp.
// Variables are `inline`, so every file sees the same one.
#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/EffectGameObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/HardStreak.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/SliderNode.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/RingObject.hpp>

#ifdef GEODE_IS_WINDOWS
#include <Windows.h>
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cctype>
#include <climits>
#include <cmath>
#include <complex>
#include <deque>
#include <filesystem>
#include <functional>
#include <fstream>
#include <map>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace geode::prelude;

#include "synca.hpp"

namespace synca {
    constexpr int HOOK_PRIORITY = -1000000;
    constexpr size_t PANEL_LINES = 4;
    constexpr int SPIDER_LAND = 12;

    constexpr uint64_t typeBit(GameObjectType type) {
        return 1ull << static_cast<int>(type);
    }

    constexpr uint64_t COLLIDING_TYPES =
        typeBit(GameObjectType::Solid) |
        typeBit(GameObjectType::Hazard) |
        typeBit(GameObjectType::Slope) |
        typeBit(GameObjectType::CollisionObject) |
        typeBit(GameObjectType::AnimatedHazard);

    constexpr uint64_t HAZARD_TYPES =
        typeBit(GameObjectType::Hazard) |
        typeBit(GameObjectType::AnimatedHazard);

    constexpr uint64_t INTERACT_TYPES =
        typeBit(GameObjectType::YellowJumpPad) |
        typeBit(GameObjectType::PinkJumpPad) |
        typeBit(GameObjectType::RedJumpPad) |
        typeBit(GameObjectType::GravityPad) |
        typeBit(GameObjectType::SpiderPad) |
        typeBit(GameObjectType::YellowJumpRing) |
        typeBit(GameObjectType::PinkJumpRing) |
        typeBit(GameObjectType::RedJumpRing) |
        typeBit(GameObjectType::GravityRing) |
        typeBit(GameObjectType::GreenRing) |
        typeBit(GameObjectType::DropRing) |
        typeBit(GameObjectType::CustomRing) |
        typeBit(GameObjectType::DashRing) |
        typeBit(GameObjectType::GravityDashRing) |
        typeBit(GameObjectType::SpiderOrb) |
        typeBit(GameObjectType::InverseGravityPortal) |
        typeBit(GameObjectType::NormalGravityPortal) |
        typeBit(GameObjectType::GravityTogglePortal);

    constexpr uint64_t STOP_TYPES =
        typeBit(GameObjectType::ShipPortal) |
        typeBit(GameObjectType::CubePortal) |
        typeBit(GameObjectType::BallPortal) |
        typeBit(GameObjectType::UfoPortal) |
        typeBit(GameObjectType::WavePortal) |
        typeBit(GameObjectType::RobotPortal) |
        typeBit(GameObjectType::SpiderPortal) |
        typeBit(GameObjectType::SwingPortal) |
        typeBit(GameObjectType::DualPortal) |
        typeBit(GameObjectType::SoloPortal) |
        typeBit(GameObjectType::TeleportPortal) |
        typeBit(GameObjectType::TeleportOrb);

    constexpr uint64_t MODE_TYPES =
        typeBit(GameObjectType::ShipPortal) |
        typeBit(GameObjectType::CubePortal) |
        typeBit(GameObjectType::BallPortal) |
        typeBit(GameObjectType::UfoPortal) |
        typeBit(GameObjectType::WavePortal) |
        typeBit(GameObjectType::RobotPortal) |
        typeBit(GameObjectType::SpiderPortal) |
        typeBit(GameObjectType::SwingPortal);

    constexpr uint64_t SIZE_TYPES =
        typeBit(GameObjectType::RegularSizePortal) |
        typeBit(GameObjectType::MiniSizePortal);

    bool hasType(uint64_t mask, GameObject* object);
    float speedPortalValue(int id);

    std::string stageText();
    std::string stageShortText();
    std::string forecastText();
    void drawRealTrail();
    void ghostAudit(PlayerObject* real, PlayerObject* ghost);
    void deathSnapshot(PlayLayer* layer, float percent);
    int fullWaveHorizon(bool mini, bool alternate);
    void sendButton(PlayLayer* layer, bool down);
    float stepScale();
    int st(int ticks240);
    int updateAlternatePhase(bool wasDown, int observedTicks);
    bool alternatePhaseStable(bool wasDown);

    struct AlternatePhaseForecast {
        std::array<int, 7> intervals{};
        int count = 0;
    };

    AlternatePhaseForecast alternatePhaseForecast(bool wasDown);
    void resetAlternateRhythm();

    struct AlternatePredictionScope {
        int previous, previousDown, previousUp;
        std::array<int, 7> previousDownPattern, previousUpPattern;
        int previousDownCount, previousUpCount;

        AlternatePredictionScope(
            int period,
            int down,
            int up,
            AlternatePhaseForecast const& downPattern = {},
            AlternatePhaseForecast const& upPattern = {}
        )
          : previous(buf.altPredictionEvery),
            previousDown(buf.altPredictionDownEvery),
            previousUp(buf.altPredictionUpEvery),
            previousDownPattern(buf.altPredictionDownPattern),
            previousUpPattern(buf.altPredictionUpPattern),
            previousDownCount(buf.altPredictionDownPatternCount),
            previousUpCount(buf.altPredictionUpPatternCount) {
            buf.altPredictionEvery = period;
            buf.altPredictionDownEvery = down;
            buf.altPredictionUpEvery = up;
            buf.altPredictionDownPattern = downPattern.intervals;
            buf.altPredictionUpPattern = upPattern.intervals;
            buf.altPredictionDownPatternCount = downPattern.count;
            buf.altPredictionUpPatternCount = upPattern.count;
        }

        ~AlternatePredictionScope() {
            buf.altPredictionEvery = previous;
            buf.altPredictionDownEvery = previousDown;
            buf.altPredictionUpEvery = previousUp;
            buf.altPredictionDownPattern = previousDownPattern;
            buf.altPredictionUpPattern = previousUpPattern;
            buf.altPredictionDownPatternCount = previousDownCount;
            buf.altPredictionUpPatternCount = previousUpCount;
        }
    };

    struct Watched {
        double x;
        double y;
        int movedTick;
        double vx = 0.0;
        double vy = 0.0;
        double pvx = 0.0;
        double pvy = 0.0;
        double rot = 0.0;
        double vrot = 0.0;
    };

    constexpr int MOVER_TICKS = 120;
    constexpr size_t WATCH_LIMIT = 4096;
    inline std::unordered_map<GameObject*, Watched> watched;

    struct Drift {
        std::vector<CCPoint> path;
        bool active = false;
        int index = -1;
        int compared = 0;
        float maxErr = 0.f;
        int maxAt = 0;
    };

    inline Drift drift;
    ccColor3B lineColor(std::string const& line);
    void refreshPanel();

    constexpr size_t EXPORT_LINES = 400;
    inline std::deque<std::string> exportLines;
    inline int logClock = 0;
    void sayLine(std::string const& msg);
    bool isGhost(PlayerObject* p);
    void resetPending();
    void readSettings();

    inline int watchdogUntil = 0;
    inline int watchdogStrikes = 0;
    void clickBudget();
    void applyStage();
    void refreshWatermark();
    void refreshAutoTag();
    void updateProgressStageBand(PlayLayer* layer);

    size_t memorySpots();
    void exportConsole();
    std::string stageText();
    void dropGhosts();
    PlayerObject* makeGhost(PlayLayer* layer);
    void sweepGhostLayer();
    bool gameHolds(PlayerObject* player);

    struct InputSlot {
        bool realInput = false, appliedInput = false, isPlayer1 = false;
        std::deque<QueuedInput> queue;
        int shift = 0, releaseShift = 0;
        int sinceInput = 999, rapid = 0, altRapid = 0;
        std::array<int, 7> altDownSamples{}, altUpSamples{};
        int altDownSampleCount = 0, altUpSampleCount = 0;
        int altDownSampleNext = 0, altUpSampleNext = 0;
        int altDownEvery = 7, altUpEvery = 7, altWaveDelay = 0;
        bool autoReleased = false, autoClicked = false;
        bool swallowRelease = false, autoDash = false;
        int autoClickAge = 0;
    };

    inline InputSlot slotP2;
    void swapInputSlot(InputSlot& s);

    struct P2Context {
        explicit P2Context(PlayLayer* layer) {
            g_p2.active = true;
            swapInputSlot(slotP2);

            if (g_p2.needsReset) {
                g_p2.needsReset = false;
                buf.queue.clear();
                buf.shift = 0;
                buf.releaseShift = 0;
                buf.realInput = buf.appliedInput = gameHolds(layer->m_player2);
                buf.isPlayer1 = false;
                resetAlternateRhythm();
                buf.rapid = 0;
                buf.sinceInput = 999;
                buf.autoReleased = buf.autoClicked =
                    buf.swallowRelease = buf.autoDash = false;
                buf.autoClickAge = 0;
            }
        }

        ~P2Context() {
            swapInputSlot(slotP2);
            g_p2.active = false;
        }

        P2Context(P2Context const&) = delete;
        P2Context& operator=(P2Context const&) = delete;
    };

    bool p2OwnBuffer(PlayLayer* layer);
    void syncHeld(PlayLayer* layer);
    void sendButton(PlayLayer* layer, bool down);
    void pressGhost(PlayerObject* ghost, bool down);
    void copyState(PlayerObject* ghost, PlayerObject* real);

    constexpr int HOLD_SAMPLES = 8;

    struct HoldStats {
        int samples[HOLD_SAMPLES] = {};
        int count = 0;
        int index = 0;

        void add(int ticks) {
            samples[index] = std::clamp(ticks, 1, 240);
            index = (index + 1) % HOLD_SAMPLES;
            count = std::min(count + 1, HOLD_SAMPLES);
        }

        int pick(int fallback, int percent) const {
            if (count == 0) {
                return fallback;
            }

            int tmp[HOLD_SAMPLES];
            std::copy(samples, samples + count, tmp);
            int at = std::min(count - 1, count * percent / 100);
            std::nth_element(tmp, tmp + at, tmp + count);
            return tmp[at];
        }
    };

    inline HoldStats tapHold, robotHold;

    enum class InputKind { Tap, Wave, Robot, Other };
    inline int pressTick = -1;
    inline InputKind pressKind = InputKind::Other;
    InputKind kindOf(PlayerObject* p);
    void recordRealInput(bool down, PlayerObject* p1);
    void forgetPress();
    int holdEstimate();
    void watchObject(GameObject* object);

    inline std::vector<GameObject*> movingNow;
    void updateWatched();

    struct Mover {
        GameObject* object;
        double x, y, vx, vy;
        double turn = 0.0;
        double rotX = 0.0, rotY = 0.0, vrot = 0.0;
        double ax = 0.0, ay = 0.0;
        int accelSteps = 0;
    };

    inline std::vector<Mover> movers;
    void collectMovers();
    void placeMovers(int steps);
    void finishDrift(char const* why);
    void driftStep(PlayerObject* real);

    constexpr float SLICE = 15.f;
    constexpr int OUTCOME_TICKS = 90;

    struct Spot {
        uint32_t ok = 0;
        uint32_t bad = 0;
        uint32_t deaths = 0;
        uint32_t delaySum = 0;
        uint32_t last = 0;
    };

    inline std::unordered_map<int, Spot> memory;
    inline std::string memoryKey;
    inline bool memoryDirty = false;
    inline int memoryUpdates = 0;

    struct PendingOutcome {
        bool active = false;
        int slice = 0;
        int tick = 0;
        int delay = 0;
        bool skipped = false;
    };

    inline PendingOutcome pending;

    inline float frontierBest = 0.f;
    int sliceOf(PlayerObject* p);
    Spot spotAround(int slice);

    // Geode 6 uses asp::fs::Path for save-directory paths.
    asp::fs::Path memoryFile();

    size_t memorySpots();
    void saveMemory();
    void loadMemory(GJGameLevel* level);
    void memoryChanged();
    void creditPending();
    void memoryNote(PlayerObject* p1, int delay);
    void memoryTick();
    bool memorySaysSkip(int slice);
    void memoryDeath();
    int memoryDelay(int slice);
    float memoryHardestX();
    bool memoryRisky(int slice);
    void snapshotObject(GameObject* object);

    struct NodeMark {
        CCNode* node;
        unsigned count;
    };

    inline std::vector<NodeMark> levelMarks;
    void markLevelNodes(PlayLayer* layer);
    void sweepLevelNodes();
    void restoreObjects();
    void advanceGhost(PlayerObject* ghost, float dt);
    void checkGhost(PlayLayer* layer, PlayerObject* ghost, float dt);
    void setGhostMode(PlayerObject* ghost, GameObjectType type);
    bool isFlying(PlayerObject* player);
    void releaseAutoClicks();

    enum class SimEnd { Ok, StopSearch };

    int simulate(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        int delay,
        bool down,
        int horizon,
        int releaseAfter,
        int stopAt,
        SimEnd* end
    );

    inline std::chrono::steady_clock::time_point clickStart;
    inline bool clickTimed = false;
    double clickMs();
    bool clickOverTime();
    double searchBudget();

    struct ClickTimer {
        ClickTimer() {
            clickStart = std::chrono::steady_clock::now();
            clickTimed = true;
        }

        ~ClickTimer() {
            clickTimed = false;
        }
    };

    int simulateOrbs(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        int delay,
        bool down,
        int horizon,
        int releaseAfter,
        int stopAt,
        SimEnd* end
    );

    std::vector<CCPoint> recordRun(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        int delay,
        bool down,
        int horizon,
        int releaseAfter,
        bool* died = nullptr,
        bool traceThroughHits = false,
        int* collisionAt = nullptr
    );

    void drawPath(
        std::vector<CCPoint> const& path,
        int delay,
        ccColor4F color,
        int collisionAt = -1,
        CCDrawNode* node = nullptr
    );

    struct RouteChoice {
        std::vector<CCPoint> path;
        int delay = 0;
        int hit = -1;
        bool idle = true;
        bool survives = false;
        float clear = 1000.f;
    };

    inline std::vector<CCPoint> hazardPts;
    inline std::vector<CCPoint> solidPts;
    inline bool hazardsScanned = false;
    void ensureHazards(PlayLayer* layer);
    float routeClearance(std::vector<CCPoint> const& path);

    RouteChoice chooseRoute(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        bool down,
        int horizon,
        int releaseAfter,
        int maxDelay,
        double limitMs
    );

    void showPaths(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        int chosen,
        bool down,
        int horizon,
        int releaseAfter
    );

    void startDrift(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        int delay,
        bool down,
        int horizon,
        int releaseAfter
    );

    void decided(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        int delay,
        bool down,
        int horizon,
        int releaseAfter
    );

    int fullWaveHorizon(bool mini, bool alternate = false);

    int alignOrb(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        int horizon,
        int releaseAfter,
        int learned,
        int maxDelay,
        int* landed
    );

    inline int dbgBestK = 0;
    inline int dbgBestRet = -1;

    bool probeGap(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        int& holdLife,
        int& idleLife
    );

    constexpr int WAVE_TURN_MARGINS[] = { 4, 8, 12 };
    constexpr int WAVE_MIN_TURN = 6;
    constexpr int WAVE_ESCAPE = 16;
    int waveScore(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        int delay,
        bool down,
        int horizon,
        int target,
        SimEnd* end
    );

    constexpr int ROBOT_HOLDS[] = { 6, 14, 26, 45 };
    inline int robotUsedHold = -1;
    inline bool quickScore = false;

    int robotScore(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        int delay,
        int horizon,
        int target,
        SimEnd* end
    );

    constexpr int SPIDER_RETAP[] = { 4, 8, 12 };
    constexpr int SPIDER_MIN_RETAP = 4;

    int spiderScore(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        int delay,
        int horizon,
        int releaseAfter,
        int target,
        SimEnd* end
    );

    constexpr int SAME_CRASH_TRIES = 4;
    inline bool crashFixed = false;
    inline bool longDelayBypass = false;
    inline bool bandsPausedByHand = false;

    struct ForecastStats {
        int n = 0;
        long absSum = 0;
        long sum = 0;
        int last = 0;
    };

    inline ForecastStats altForecast;

    struct TrailPoint {
        CCPoint pos;
        float err;
    };

    inline std::deque<TrailPoint> realTrail;
    bool sameCrash(int k, int ret, int base, int& streak);
    int delayStep(int k);
    int nextDelay(int k, int maxDelay);

    int searchSmallest(
        int horizon,
        int maxDelay,
        int base,
        int* landed,
        std::function<int(int, int, SimEnd*)> const& score,
        double budget = -1.0,
        bool quiet = false,
        bool needFull = false
    );

    int searchTwoPass(
        int horizon,
        int maxDelay,
        int base,
        int* landed,
        std::function<int(int, int, SimEnd*)> const& score,
        bool needFull = false
    );

    constexpr int SHIP_RECOVER[] = { 8, 16, 24 };
    int shipScore(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        int delay,
        bool down,
        int horizon,
        int target,
        SimEnd* end
    );

    constexpr int UFO_REFLAP[] = { 6, 12, 18 };
    int ufoScore(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        int delay,
        int horizon,
        int releaseAfter,
        int target,
        SimEnd* end
    );

    inline bool marginUsed = false;

    int searchWave(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        bool down,
        int horizon,
        int maxDelay,
        int base,
        int* landed,
        bool requireFullSurvival = false,
        int preferredDelay = 0
    );

    int searchAlternateWave(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        bool down,
        int horizon,
        int maxDelay,
        int base,
        int preferredDelay,
        int* landed,
        int smoothTarget = -1
    );

    int searchDelay(
        PlayLayer* layer,
        PlayerObject* p1,
        PlayerObject* p2,
        bool dual,
        bool down,
        bool anyWave,
        int horizon,
        int maxDelay,
        int releaseAfter,
        int base,
        int* landed,
        bool needFull = false,
        int preferredDelay = 0
    );

    struct BenchRun {
        float startX = 0.f, startY = 0.f, dt = TICK;
        std::vector<std::pair<int, bool>> inputs;
        std::vector<CCPoint> track;
    };

    inline BenchRun benchLive;
    inline bool benchRecording = false;
    inline bool benchNeedStart = false;
    inline bool benchPending = false;
    inline std::string lastBench;

    std::filesystem::path benchFile();
    size_t benchSavedTicks();
    bool benchLoad(BenchRun& r);
    void benchStart(PlayLayer* layer, PlayerObject* p1);
    void benchInput(bool down);
    void benchStep(PlayerObject* p1);

    inline BenchRun benchBest;
    inline size_t benchBestTicks = 0;
    inline bool benchBestDirty = false;
    void benchFinish();
    void benchFlush();
    void benchCheck(PlayLayer* layer, PlayerObject* p1);
    void livePath(PlayLayer* layer, PlayerObject* p1);
    void queueInput(int ticks, bool down);

    struct Stats {
        int saves = 0;
        int earlySum = 0;
        int attempts = 0;
        std::map<int, int> savesAt;
        int altEdges = 0;
        int altAdjusted = 0;
        int altNoGain = 0;
        int altMarginRejected = 0;
        int altPortalPass = 0;
        int altDelaySum = 0;
    };

    inline Stats attemptStats;
    inline Stats sessionStats;
    inline std::string statsKey;

    enum class AlternateResult { Adjusted, NoGain, MarginRejected, PortalPass };

    struct AltEdge {
        int tick;
        AlternateResult result;
        int delay;
    };

    inline std::deque<AltEdge> altRecent;
    void noteAlternateResult(AlternateResult result, int delay = 0);
    void altDeathReport(float percent);
    void noteSave(PlayLayer* layer, int ticks);
    std::string attemptSummary();
    void endAttempt();
    bool trainInstead(PlayLayer* layer, int ticks, bool down, char const* what);

    constexpr char const* PROFILE_KEYS[] = {
        "robust-saves", "orb-align", "orb-timing", "level-memory",
        "more-time-death-spots", "ship-buffer", "ufo-smart", "ball-smart",
        "swing-smart", "cbf-sync", "predict-moving-objects", "training-mode"
    };

    struct Globals {
        bool have = false;
        std::vector<bool> values;
        std::string setup;
    };

    inline Globals globals;
    std::string profileKey();
    void saveProfile();
    void restoreGlobals();
    void loadProfile();
    void recoverGlobals();
    void refreshHeatmap();
    std::string statsText();
    bool intercept(GJBaseGameLayer* self, bool down, bool isPlayer1);
    void cycleStage(int dir);

    constexpr int AUTO_MARGIN = 2;
    inline int autoCooldownUntil = 0;

    struct AutoPlan {
        bool valid = false;
        bool toggleTo = false;
        int actTick = 0;
        int replanAt = 0;
        int slack = 0;
        int life = 0;
    };

    inline AutoPlan autoPlan;
    void tryAutoRelease(PlayLayer* layer, PlayerObject* p1);
    void tryAutoClick(PlayLayer* layer, PlayerObject* p1);
    void updateAutoTagFade();
    void updateNextModeHud(PlayLayer* layer);
    void tryShipGuard(PlayLayer* layer, PlayerObject* p1);
    void endFrameSpam(PlayLayer* layer, char const* why);
    void tickFrameSpam(PlayLayer* layer, PlayerObject* p1);
    void deliverPending(PlayLayer* layer, PlayerObject* player);
    std::string levelHardestText();
    void forgetLevelMemory();
    void requestRunCheck();
    MenuTelemetry sessionTelemetry();
    void applyHudLayout();
    void refreshOrbDot();
} // namespace synca
