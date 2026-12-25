#ifndef COMPANION_STATE_MACHINE_HPP
#define COMPANION_STATE_MACHINE_HPP

#include <cstdint>

enum class CompanionState : uint8_t {
    Init = 0,
    Armed = 1,
    Failsafe = 2,
    OtaVerify = 3,
};

class StateMachine {
  public:
    static constexpr uint64_t kFailsafeTimeoutMs = 1000;

    void reset();
    void on_valid_frame(uint64_t now_ms);
    void on_tick(uint64_t now_ms);
    void enter_ota();
    void leave_ota(uint64_t now_ms);

    CompanionState state() const {
        return state_;
    }
    uint64_t last_valid_ms() const {
        return last_valid_ms_;
    }
    bool has_valid() const {
        return has_valid_;
    }

  private:
    CompanionState state_{CompanionState::Init};
    uint64_t last_valid_ms_{0};
    bool has_valid_{false};
};

const char* state_name(CompanionState state);

#endif
