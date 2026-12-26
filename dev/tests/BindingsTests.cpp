#include <NoLimit/Core/Keybind.hpp>

#include <NoLimit/Aiming/AimingEngine.hpp>
#include <NoLimit/Inference/YoloDetector.hpp>
#include <gtest/gtest.h>

using namespace nolimit;
TEST(InputBindings, KeyboardMouseAndLegacyNamesMapConsistently) {
    EXPECT_EQ(input::virtual_key("MouseRight"),VK_RBUTTON);
    EXPECT_EQ(input::virtual_key("Right"),VK_RBUTTON);
    EXPECT_EQ(input::virtual_key("ArrowRight"),VK_RIGHT);
    EXPECT_EQ(input::virtual_key("MouseBack"),VK_XBUTTON1);
    EXPECT_EQ(input::virtual_key("MouseForward"),VK_XBUTTON2);
    EXPECT_EQ(input::virtual_key("AltRight"),VK_RMENU);
    EXPECT_EQ(input::virtual_key("KeyK"),'K');
    EXPECT_EQ(input::virtual_key("Digit4"),'4');
    EXPECT_EQ(input::virtual_key("Numpad4"),VK_NUMPAD4);
    EXPECT_EQ(input::virtual_key("F24"),VK_F24);
    EXPECT_EQ(input::virtual_key("F25"),0);
    EXPECT_EQ(input::virtual_key("F2junk"),0);
    EXPECT_EQ(input::virtual_key(""),0);
    EXPECT_EQ(input::virtual_key("garbage"),0);
}
TEST(InputBindings, EitherAssignedBindingCanActivateAndReleaseStopsIt) {
    EXPECT_TRUE(input::binding_active("KeyK","MouseRight",true,false));
    EXPECT_TRUE(input::binding_active("KeyK","MouseRight",false,true));
    EXPECT_FALSE(input::binding_active("KeyK","MouseRight",false,false));
    EXPECT_FALSE(input::binding_active("","",true,true));
    EXPECT_TRUE(input::binding_active("","MouseRight",false,true));
}
TEST(InputBindings, AcceptsFourAlternativesAndRejectsDuplicatePhysicalKeys) {
    EXPECT_TRUE(input::valid_binding_list("KeyK|MouseRight|ShiftLeft|MouseBack"));
    EXPECT_FALSE(input::valid_binding_list("Right|MouseRight"));
    EXPECT_FALSE(input::valid_binding_list("KeyA|KeyB|KeyC|KeyD|KeyE"));
    EXPECT_FALSE(input::valid_binding_list("KeyK||MouseRight"));
    EXPECT_FALSE(input::valid_binding_list("KeyK|"));
    EXPECT_TRUE(input::any_binding("KeyK|MouseRight",[](auto key){return input::virtual_key(key)==VK_RBUTTON;}));
}
TEST(ClickManagement, HoldsWhileInsideAndReleasesOnExitOrDisarm) {
    aiming::ClickManagement click;
    aiming::AimSettings s;
    s.click_management_enabled=true;
    s.click_button=3;
    s.click_delay_ms=60;
    std::vector<std::pair<unsigned,bool>> sent;
    bool accept=true;
    const auto send=[&](unsigned button,bool down){if(!accept)return false;sent.emplace_back(button,down);return true;};
    click.update(s,true,true,true,1000,send);
    click.update(s,true,false,true,1050,send);
    click.update(s,true,true,true,1060,send);
    EXPECT_TRUE(sent.empty());
    click.update(s,true,true,true,1120,send);
    ASSERT_EQ(sent.size(),1);
    EXPECT_EQ(sent.front(),(std::pair{3U,true}));
    click.update(s,true,true,false,8000,send);
    EXPECT_EQ(sent.size(),1);
    click.update(s,true,false,false,8010,send);
    ASSERT_EQ(sent.size(),2);
    EXPECT_EQ(sent.back(),(std::pair{3U,false}));
    click.update(s,true,true,true,8020,send);
    EXPECT_EQ(sent.size(),2);
    click.update(s,true,true,true,8080,send);
    EXPECT_EQ(click.pressed(),3);
    accept=false;
    click.update(s,false,true,false,8090,send);
    EXPECT_EQ(click.pressed(),3);
    accept=true;
    click.update(s,false,true,false,8100,send);
    EXPECT_EQ(click.pressed(),-1);
    EXPECT_EQ(click.clicks(),2);
    EXPECT_EQ(sent.back(),(std::pair{3U,false}));
}
TEST(ClickManagement, RequiresTheExactCenterInsideTheSelectedClass) {
    const Detection body{{490,480,20,60},.95F,0};
    const Detection head{{530,490,20,20},.95F,1};
    EXPECT_TRUE(aiming::click_box_contains(body,0,1,500,500));
    EXPECT_TRUE(aiming::click_box_contains(body,1,1,500,500));
    EXPECT_FALSE(aiming::click_box_contains(body,2,1,500,500));
    EXPECT_FALSE(aiming::click_box_contains(head,2,1,500,500));
    EXPECT_TRUE(aiming::click_box_contains(head,2,1,540,500));
    EXPECT_FALSE(aiming::click_box_contains(head,2,-1,540,500));
}
TEST(ClickManagement, CenterZoneMovesWithMeasuredCameraShift) {
    const Detection box{{480,480,40,40},.95F,0};
    EXPECT_TRUE(aiming::click_box_contains(box,0,-1,518,500));
    EXPECT_FALSE(aiming::click_box_contains(box,0,-1,518,500,50));
    EXPECT_TRUE(aiming::click_box_contains(box,0,-1,518,500,50,{18,0,true}));
    EXPECT_FALSE(aiming::click_box_contains(box,0,-1,518,500,50,{18,0,false}));
    EXPECT_FALSE(aiming::click_box_contains(box,0,-1,500,500,50,{18,0,true}));
    EXPECT_TRUE(aiming::click_box_contains(box,0,-1,510,510,50));
}
TEST(ClickManagement, SingleClickReleasesInsideBoxAndRespectsAManualPress) {
    aiming::ClickManagement click;
    aiming::AimSettings s;
    s.click_management_enabled=true;
    s.click_tap_on_entry=true;
    std::vector<std::pair<unsigned,bool>> sent;
    const auto send=[&](unsigned button,bool down){sent.emplace_back(button,down);return true;};
    click.update(s,true,true,true,1000,send);
    ASSERT_EQ(sent.size(),1);
    EXPECT_EQ(sent.back(),(std::pair{0U,true}));
    click.update(s,true,true,true,1030,send);
    EXPECT_EQ(sent.size(),1);
    click.update(s,true,true,true,1040,send);
    ASSERT_EQ(sent.size(),2);
    EXPECT_EQ(sent.back(),(std::pair{0U,false}));
    click.update(s,true,true,true,4000,send);
    EXPECT_EQ(sent.size(),2);
    click.update(s,true,false,true,4010,send);
    click.update(s,true,true,false,4020,send);
    click.update(s,true,true,true,4100,send);
    EXPECT_EQ(sent.size(),2);
    click.update(s,true,false,true,4110,send);
    click.update(s,true,true,true,4120,send);
    EXPECT_EQ(sent.size(),3);
}
TEST(ClickManagement, AimAssistRequiresAnOptedInAcceptedAndHeldPress) {
    aiming::ClickManagement click;
    aiming::AimSettings s;
    s.enabled=true;
    s.click_management_enabled=true;
    bool accept=false;
    const auto send=[&](unsigned,bool){return accept;};
    click.update(s,true,true,true,1000,send);
    EXPECT_FALSE(click.assists_aim(s));
    accept=true;
    click.update(s,true,true,true,1010,send);
    EXPECT_FALSE(click.assists_aim(s));
    s.click_aim_assist=true;
    EXPECT_TRUE(click.assists_aim(s));
    s.enabled=false;
    EXPECT_FALSE(click.assists_aim(s));
    s.enabled=true;
    accept=false;
    click.update(s,true,false,true,1020,send);
    EXPECT_GE(click.pressed(),0);
    EXPECT_FALSE(click.assists_aim(s));
    accept=true;
    click.update(s,true,false,true,1030,send);
    EXPECT_LT(click.pressed(),0);
    EXPECT_FALSE(click.assists_aim(s));
}
TEST(AimingDefaults, AimIsDisabledWithRightMouseAsSecondaryDefault) {
    aiming::AimSettings s;
    EXPECT_FALSE(s.enabled);EXPECT_FALSE(s.auto_fire);EXPECT_FALSE(s.track_target);
    EXPECT_FALSE(s.sticky_aim);EXPECT_FALSE(s.target_head);EXPECT_FALSE(s.prediction_enabled);
    EXPECT_STREQ(s.aim_keybind,"");EXPECT_STREQ(s.second_aim_keybind,"MouseRight");
    aiming::AimingEngine engine;DetectionBatch batch;batch.count=1;
    batch.detections[0]={{0,0,100,100},.9F,0};
    EXPECT_FALSE(engine.update(batch,s,50,50,100,100));
    s.enabled=true;s.detection_area=0;
    EXPECT_FALSE(engine.update(batch,s,50,50,100,100));
    EXPECT_FALSE(engine.is_active());EXPECT_EQ(engine.target_x(),-1);
    EXPECT_FALSE(engine.is_trigger_pressed());
}
TEST(AimingSettings, UpdatePublishesTheSameSnapshotForSmoothingWithoutActivation) {
    aiming::AimSettings settings;settings.smoothing=75;settings.x_offset=12;
    aiming::AimingEngine engine;DetectionBatch empty;
    EXPECT_FALSE(engine.update(empty,settings,50,50,100,100));
    EXPECT_FLOAT_EQ(engine.get_settings().smoothing,75);
    EXPECT_EQ(engine.get_settings().x_offset,12);
    EXPECT_FALSE(engine.is_active());
}
