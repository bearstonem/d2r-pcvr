#pragma once
// [render] area_unload: when the game is told that it has less graphics memory (area_memory.h tells it).
// No game or D3D types: steamvr/area_trim_test.cpp checks it.
#include <algorithm>
#include <cstdint>

namespace areatrim {

inline constexpr uint64_t MB = 1024ull * 1024ull;
inline constexpr uint64_t SettleMs = 3000;    // after the last change of area: the new one's own pictures load first, at the real limit
inline constexpr uint64_t HoldMs = 5000;      // how long the lower limit is told
inline constexpr uint64_t AfterMs = 20000;    // then one more look at what the game uses
inline constexpr uint64_t LeastBudget = 1024 * MB;   // never told less than this

// Worth asking: four fifths of the real limit in use, or more. A card with room keeps its old areas, which load faster again.
constexpr bool Full(uint64_t usage, uint64_t budget) { return budget > 0 && usage >= budget / 5 * 4; }
// The limit told: a quarter less than the smaller of what is in use and what there is. 0: none lower than the real one.
constexpr uint64_t Told(uint64_t usage, uint64_t budget) {
    const uint64_t told = std::max(std::min(usage, budget) / 4 * 3, LeastBudget);
    return told < budget ? told : 0;
}

enum class Step : unsigned char {
    None,
    Room,    // the card has room: nothing told
    Lower,   // the lower limit from now on
    Lift,    // the real one again
    After,   // AfterMs later: the last look
};

class Plan {
public:
    // Another area. A lower limit still told is lifted: the new area loads at the real one. True when there was one.
    bool Changed(uint64_t now) {
        const bool lower = state_ == State::Lower;
        state_ = State::Settling;
        since_ = now;
        return lower;
    }
    void Stop() { state_ = State::Idle; }
    // Whether Next has something to say: the card's memory is only read then.
    bool Due(uint64_t now) const { return state_ != State::Idle && now - since_ >= Wait(); }
    Step Next(uint64_t now, uint64_t usage, uint64_t budget) {
        if (!Due(now)) return Step::None;
        since_ = now;
        switch (state_) {
            case State::Settling:
                if (!Full(usage, budget) || !Told(usage, budget)) { state_ = State::Idle; return Step::Room; }
                state_ = State::Lower;
                return Step::Lower;
            case State::Lower: state_ = State::Watching; return Step::Lift;
            case State::Watching: state_ = State::Idle; return Step::After;
            default: return Step::None;
        }
    }

private:
    enum class State : unsigned char { Idle, Settling, Lower, Watching };
    uint64_t Wait() const { return state_ == State::Settling ? SettleMs : state_ == State::Lower ? HoldMs : AfterMs; }
    State state_ = State::Idle;
    uint64_t since_ = 0;
};

}  // namespace areatrim
