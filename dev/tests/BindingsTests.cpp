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
TEST(AimingDefaults, DisabledAndUnassignedSettingsProduceNoDesktopInput) {
    aiming::AimSettings s;
    EXPECT_FALSE(s.enabled);EXPECT_FALSE(s.auto_fire);EXPECT_FALSE(s.track_target);
    EXPECT_FALSE(s.sticky_aim);EXPECT_FALSE(s.target_head);EXPECT_FALSE(s.prediction_enabled);
    EXPECT_STREQ(s.aim_keybind,"");EXPECT_STREQ(s.second_aim_keybind,"");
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
