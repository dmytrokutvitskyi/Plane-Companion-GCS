#include "state_machine.hpp"

void StateMachine::reset() {
    state_ = CompanionState::Init;
    last_valid_ms_ = 0;
    has_valid_ = false;
}

void StateMachine::on_valid_frame(uint64_t now_ms) {
    last_valid_ms_ = now_ms;
    has_valid_ = true;
    if (state_ != CompanionState::OtaVerify) {
        state_ = CompanionState::Armed;
    }
}

void StateMachine::on_tick(uint64_t now_ms) {
    if (state_ == CompanionState::OtaVerify || !has_valid_) {
        return;
    }
    if (now_ms >= last_valid_ms_ && (now_ms - last_valid_ms_) > kFailsafeTimeoutMs) {
        state_ = CompanionState::Failsafe;
    }
}

void StateMachine::enter_ota() {
    state_ = CompanionState::OtaVerify;
}

void StateMachine::leave_ota(uint64_t now_ms) {
    if (has_valid_ && now_ms >= last_valid_ms_ && (now_ms - last_valid_ms_) <= kFailsafeTimeoutMs) {
        state_ = CompanionState::Armed;
    } else if (has_valid_) {
        state_ = CompanionState::Failsafe;
    } else {
        state_ = CompanionState::Init;
    }
}

const char* state_name(CompanionState state) {
    switch (state) {
    case CompanionState::Init:
        return "INIT";
    case CompanionState::Armed:
        return "ARMED";
    case CompanionState::Failsafe:
        return "FAILSAFE";
    case CompanionState::OtaVerify:
        return "OTA_VERIFY";
    }
    return "UNKNOWN";
}
