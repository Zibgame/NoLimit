#include <NoLimit/Core/Keybind.hpp>
#include <NoLimit/Aiming/TargetSelection.hpp>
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
TEST(TargetSelection, DisabledAndAllThreeCriteriaHaveDistinctResults) {
    DetectionBatch batch;batch.count=3;
    batch.detections[0]={{0,0,20,20},.95F,0};
    batch.detections[1]={{90,90,20,20},.7F,0};
    batch.detections[2]={{190,90,20,20},.6F,0};
    aiming::AimSettings settings;settings.aim_boundary=1;settings.detection_area=3;
    EXPECT_FALSE(aiming::select_detection(batch,settings,200,100,220,200).found);
    settings.detection_area=0;
    EXPECT_FLOAT_EQ(aiming::select_detection(batch,settings,200,100,220,200).x,200);
    settings.detection_area=1;
    EXPECT_FLOAT_EQ(aiming::select_detection(batch,settings,200,100,220,200).x,100);
    settings.detection_area=2;
    EXPECT_FLOAT_EQ(aiming::select_detection(batch,settings,200,100,220,200).x,10);
}
TEST(TargetSelection, AlignmentAndEnabledPercentageOffsetsAffectTheActualPoint) {
    DetectionBatch batch;batch.count=1;batch.detections[0]={{100,100,40,80},.8F,0};
    aiming::AimSettings s;s.detection_area=0;
    EXPECT_FLOAT_EQ(aiming::select_detection(batch,s,0,0,200,200).y,108);
    s.aim_boundary=1;EXPECT_FLOAT_EQ(aiming::select_detection(batch,s,0,0,200,200).y,140);
    s.aim_boundary=2;EXPECT_FLOAT_EQ(aiming::select_detection(batch,s,0,0,200,200).y,172);
    s.x_offset_pct_enabled=s.y_offset_pct_enabled=true;s.x_offset_pct=s.y_offset_pct=25;
    s.x_offset=5;s.y_offset=7;
    const auto chosen=aiming::select_detection(batch,s,0,0,200,200);
    EXPECT_FLOAT_EQ(chosen.x,115);EXPECT_FLOAT_EQ(chosen.y,127);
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
TEST(TargetSelection, DefaultFovIgnoresMouseAndRejectsOutsidePoints) {
    aiming::AimSettings settings;settings.aim_boundary=1;settings.fov_radius=50;
    ASSERT_EQ(settings.detection_area,1);
    DetectionBatch batch;batch.count=2;
    batch.detections[0]={{95,95,10,10},.6F,0};
    batch.detections[1]={{175,95,10,10},.99F,1};
    settings.target_head=true;
    const auto chosen=aiming::select_detection(batch,settings,180,100,200,200,1);
    ASSERT_TRUE(chosen.found);EXPECT_FLOAT_EQ(chosen.x,100);
    batch.detections[0].bounds.x=145; // point exactly on the circle
    EXPECT_TRUE(aiming::select_detection(batch,settings,180,100,200,200,1).found);
    batch.detections[0].bounds.x=146;
    EXPECT_FALSE(aiming::select_detection(batch,settings,180,100,200,200,1).found);
    settings.fov_radius=0;
    EXPECT_FALSE(aiming::select_detection(batch,settings,180,100,200,200,1).found);
}
TEST(TargetSelection, DecoderExcludedLocalPlayerCannotBeSelectedInFov) {
    // Local player has the highest score at the center, another player is
    // inside the circle, and a high-confidence body is outside it.
    std::array<float,21> values{100,120,180,100,100,100,10,10,10,10,10,10,
                                .8F,.7F,.99F,.1F,.1F,.1F,.95F,.1F,.1F};
    const std::array<std::int64_t,3> shape{1,7,3};
    inference::YoloOptions options;options.ignored_class=2;
    inference::YoloDecoder decoder(3);DetectionBatch batch;
    decoder.decode(values,shape,options,inference::letterbox(200,200,200,200),200,200,batch);
    ASSERT_EQ(batch.count,2);
    aiming::AimSettings settings;settings.fov_radius=50;settings.aim_boundary=1;
    const auto selected=aiming::select_detection(batch,settings,180,100,200,200);
    ASSERT_TRUE(selected.found);EXPECT_EQ(selected.detection.class_id,0);EXPECT_FLOAT_EQ(selected.x,120);
}
