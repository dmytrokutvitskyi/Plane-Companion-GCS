#include "state_machine.hpp"
#include <gtest/gtest.h>

TEST(StateMachine, InitToArmed) {
    StateMachine sm;
    EXPECT_EQ(sm.state(), CompanionState::Init);
    sm.on_valid_frame(100);
    EXPECT_EQ(sm.state(), CompanionState::Armed);
}

TEST(StateMachine, StallEntersFailsafe) {
    StateMachine sm;
    sm.on_valid_frame(0);
    sm.on_tick(1000);
    EXPECT_EQ(sm.state(), CompanionState::Armed);
    sm.on_tick(1001);
    EXPECT_EQ(sm.state(), CompanionState::Failsafe);
}

TEST(StateMachine, ResumeReturnsArmed) {
    StateMachine sm;
    sm.on_valid_frame(0);
    sm.on_tick(1500);
    EXPECT_EQ(sm.state(), CompanionState::Failsafe);
    sm.on_valid_frame(1600);
    EXPECT_EQ(sm.state(), CompanionState::Armed);
}

TEST(StateMachine, OtaVerifyHolds) {
    StateMachine sm;
    sm.on_valid_frame(0);
    sm.enter_ota();
    sm.on_tick(5000);
    EXPECT_EQ(sm.state(), CompanionState::OtaVerify);
    sm.on_valid_frame(5100);
    EXPECT_EQ(sm.state(), CompanionState::OtaVerify);
    sm.leave_ota(5100);
    EXPECT_EQ(sm.state(), CompanionState::Armed);
}
