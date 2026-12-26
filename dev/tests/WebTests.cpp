#include <NoLimit/UI/WebControl.hpp>
#include <NoLimit/Renderer/Window.hpp>
#include <NoLimit/Renderer/Renderer.hpp>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <gtest/gtest.h>
#include <fstream>
#include <future>
#include <thread>
using namespace nolimit;
using Json=nlohmann::json;
namespace {
class WebTest : public testing::Test {
protected:
    std::filesystem::path folder;
    std::unique_ptr<ui::WebControl> web;
    std::unique_ptr<httplib::Client> client;
    std::string csrf;
    void start(bool load=false,bool persist=false) {
        client.reset();web.reset();
        web=std::make_unique<ui::WebControl>(folder,ui::WebSettings{},std::vector<std::string>{"Ecran test"},0,load,persist);
        client=std::make_unique<httplib::Client>(web->url());client->set_read_timeout(5,0);
        auto result=client->Get("/api/session");
        if(!result || result->status!=200)throw std::runtime_error("Session unavailable");
        csrf=Json::parse(result->body).at("token");
    }
    void SetUp() override {
        folder=std::filesystem::temp_directory_path()/("NoLimit-WebTest-"+std::to_string(GetCurrentProcessId())+
            "-"+std::to_string(Clock::now().time_since_epoch().count()));
        ASSERT_TRUE(std::filesystem::create_directory(folder));
        std::filesystem::create_directory(folder/"web");
        std::ofstream(folder/"web"/"index.html")<<"<!doctype html><title>NoLimit test</title>";
        start();
    }
    void TearDown() override {
        client.reset();web.reset();
        if(!folder.empty())std::filesystem::remove_all(folder);
    }
    auto patch(const Json& body) {
        return client->Patch("/api/settings",httplib::Headers{{"X-NoLimit-Token",csrf}},body.dump(),"application/json");
    }
};
TEST_F(WebTest, ServesLocalAssetsAndTelemetry) {
    auto page=client->Get("/");ASSERT_TRUE(page);EXPECT_EQ(page->status,200);EXPECT_NE(page->body.find("NoLimit test"),std::string::npos);
    ui::OverlayState state;state.metrics.fps=123;state.detections=2;state.model="test model";web->publish(state);
    auto response=client->Get("/api/state");ASSERT_TRUE(response);ASSERT_EQ(response->status,200);
    const auto body=Json::parse(response->body);
    EXPECT_EQ(body["telemetry"]["renderFps"],123);EXPECT_EQ(body["telemetry"]["detections"],2);
    EXPECT_FALSE(body.contains("token"));
}
TEST_F(WebTest, AppliesAppearanceAndHeadClassWithoutLosingOtherSettings) {
    auto response=patch({{"boxes",{{"color","#3388ff"},{"opacity",.7},{"width",2.5},{"rainbow",true},{"style","corners"}}},
        {"heads",{{"classId",1},{"color","#ff0000"}}}});
    ASSERT_TRUE(response);ASSERT_EQ(response->status,200);
    std::uint64_t revision=0;ui::WebSettings settings;ASSERT_TRUE(web->changed(revision,settings));
    EXPECT_EQ(revision,2U);EXPECT_NEAR(settings.controls.boxes.color.g,136.0F/255,1e-6);
    EXPECT_NEAR(settings.controls.boxes.color.a,.7,1e-6);EXPECT_TRUE(settings.controls.boxes.corners);
    EXPECT_TRUE(settings.controls.boxes.rainbow);EXPECT_EQ(settings.controls.head_class,1);
    EXPECT_FLOAT_EQ(settings.controls.heads.color.r,1);EXPECT_FLOAT_EQ(settings.controls.confidence,.50F);
    web->applied(revision);
    auto state=client->Get("/api/state");ASSERT_TRUE(state);EXPECT_EQ(Json::parse(state->body)["appliedRevision"],revision);
}
TEST_F(WebTest, RejectsInvalidSettingsAtomically) {
    auto invalid=patch({{"boxes",{{"color","#gggggg"}}}});ASSERT_TRUE(invalid);EXPECT_EQ(invalid->status,400);
    invalid=patch({{"boxes",{{"opacity",1.2}}}});ASSERT_TRUE(invalid);EXPECT_EQ(invalid->status,400);
    invalid=patch({{"capture",{{"monitor",4}}}});ASSERT_TRUE(invalid);EXPECT_EQ(invalid->status,400);
    invalid=patch({{"unknown",true}});ASSERT_TRUE(invalid);EXPECT_EQ(invalid->status,400);
    auto state=client->Get("/api/state");ASSERT_TRUE(state);const auto body=Json::parse(state->body);
    EXPECT_EQ(body["revision"],1);EXPECT_EQ(body["settings"]["boxes"]["color"],"#00ff00");
}
TEST_F(WebTest, OverlayAlwaysOnTopCanBeDisabledAndPersists) {
    start(false,true);
    EXPECT_EQ(patch({{"overlay",{{"alwaysOnTop",false}}}})->status,200);
    EXPECT_EQ(patch({{"overlay",{{"alwaysOnTop","yes"}}}})->status,400);
    start(true,true);
    const auto state=Json::parse(client->Get("/api/state")->body)["settings"]["overlay"];
    EXPECT_EQ(state["alwaysOnTop"],false);
}
TEST_F(WebTest, StreamVisibilityDefaultsToPrivateAndPersists) {
    start(false,true);
    auto overlay=Json::parse(client->Get("/api/state")->body)["settings"]["overlay"];
    EXPECT_EQ(overlay["shareInCapture"],false);
    ASSERT_EQ(patch({{"overlay",{{"shareInCapture",true}}}})->status,200);
    EXPECT_EQ(patch({{"overlay",{{"shareInCapture","yes"}}}})->status,400);
    start(true,true);
    overlay=Json::parse(client->Get("/api/state")->body)["settings"]["overlay"];
    EXPECT_EQ(overlay["shareInCapture"],true);
    EXPECT_EQ(overlay["alwaysOnTop"],true);
    EXPECT_EQ(patch({{"overlay",{{"shareInCapture",false}}}})->status,200);
}
TEST_F(WebTest, AimDefaultsOffWithRightMouseSecondaryBinding) {
    const auto state=Json::parse(client->Get("/api/state")->body)["settings"]["tiger"];
    for(const auto* key:{"enabled","autoFire","targetHead","trackTarget","stickyAim","predictionEnabled","adsMode","xOffsetPctEnabled","yOffsetPctEnabled"})
        EXPECT_EQ(state[key],false)<<key;
    EXPECT_EQ(state["aimKeybind"],"");EXPECT_EQ(state["secondAimKeybind"],"MouseRight");
    EXPECT_EQ(state["detectionArea"],1);
}
TEST_F(WebTest, DeveloperSpeedControlsPersistAndRejectInvalidLimits) {
    start(false,true);
    const Json tuning={{"speedCeiling",6400},{"responsePct",130},{"travelPct",120},
                       {"pacingPct",150},{"rampExponent",65}};
    ASSERT_EQ(patch({{"tiger",tuning}})->status,200);
    ASSERT_EQ(patch({{"tiger",{{"travelPct",0}}}})->status,400);
    start(true,true);
    const auto saved=Json::parse(client->Get("/api/state")->body)["settings"]["tiger"];
    for (const auto& [key,value] : tuning.items()) EXPECT_EQ(saved.at(key),value);
}
TEST_F(WebTest, AimingBindingsAndSelectionsSurviveUnrelatedUpdatesAndRestart) {
    start(false,true);
    ASSERT_EQ(patch({{"tiger",{{"aimKeybind","KeyK"},{"secondAimKeybind","MouseRight"}}}})->status,200);
    ASSERT_EQ(patch({{"tiger",{{"detectionArea",1},{"aimBoundary",2}}}})->status,200);
    ASSERT_EQ(patch({{"boxes",{{"width",2}}}})->status,200);
    auto state=Json::parse(client->Get("/api/state")->body)["settings"]["tiger"];
    EXPECT_EQ(state["aimKeybind"],"KeyK");EXPECT_EQ(state["secondAimKeybind"],"MouseRight");
    EXPECT_EQ(state["detectionArea"],1);EXPECT_EQ(state["aimBoundary"],2);
    start(true,true);
    EXPECT_EQ(Json::parse(client->Get("/api/state")->body)["settings"]["tiger"],state);
    ASSERT_EQ(patch({{"tiger",{{"aimKeybind",""}}}})->status,200);
    state=Json::parse(client->Get("/api/state")->body)["settings"]["tiger"];
    EXPECT_EQ(state["aimKeybind"],"");EXPECT_EQ(state["secondAimKeybind"],"MouseRight");
}
TEST_F(WebTest, RejectsUnusableBindingNamesAndInvalidSelectionWithoutResettingSettings) {
    ASSERT_EQ(patch({{"tiger",{{"aimKeybind","MouseBack"}}}})->status,200);
    EXPECT_EQ(patch({{"tiger",{{"aimKeybind","not-a-key"}}}})->status,400);
    EXPECT_EQ(patch({{"tiger",{{"secondAimKeybind",std::string(40,'K')}}}})->status,400);
    EXPECT_EQ(patch({{"tiger",{{"detectionArea",4}}}})->status,400);
    EXPECT_EQ(patch({{"tiger",{{"mouseSensitivity",-1}}}})->status,400);
    const auto state=Json::parse(client->Get("/api/state")->body)["settings"]["tiger"];
    EXPECT_EQ(state["aimKeybind"],"MouseBack");EXPECT_EQ(state["detectionArea"],1);
}
TEST_F(WebTest, RequiresSessionAndRejectsCrossOriginOrReboundHosts) {
    auto result=client->Patch("/api/settings","{}","application/json");
    ASSERT_TRUE(result);EXPECT_EQ(result->status,403);
    result=client->Get("/api/state",httplib::Headers{{"Origin","https://untrusted.example"}});
    ASSERT_TRUE(result);EXPECT_EQ(result->status,403);
    result=client->Get("/api/state",httplib::Headers{{"Host","untrusted.example"}});
    ASSERT_TRUE(result);EXPECT_EQ(result->status,403);
}
TEST_F(WebTest, PersistsPreferencesAcrossRestarts) {
    start(false,true);
    auto result=patch({{"boxes",{{"color","#112233"},{"style","corners"}}},{"heads",{{"classId",0}}}});
    ASSERT_TRUE(result);ASSERT_EQ(result->status,200);
    ASSERT_TRUE(std::filesystem::exists(folder/"nolimit.settings.json"));
    start(true,true);
    auto state=client->Get("/api/state");ASSERT_TRUE(state);
    const auto settings=Json::parse(state->body)["settings"];
    EXPECT_EQ(settings["boxes"]["color"],"#112233");EXPECT_EQ(settings["heads"]["classId"],0);
}
TEST_F(WebTest, PersistsClickManagementAndBindingAlternatives) {
    start(false,true);
    const auto response=patch({{"tiger",{{"aimKeybind","KeyK|MouseBack"},{"secondAimKeybind","MouseRight|KeyP"},
        {"clickManagementEnabled",true},{"clickButton",3},{"clickDelayMs",120},{"clickDelayVariationMs",30},
        {"clickTarget",2},{"clickTapOnEntry",true},{"clickAimAssist",true},
        {"clickCenterOnly",true},{"clickCenterPercent",60}}}});
    ASSERT_TRUE(response);ASSERT_EQ(response->status,200);
    EXPECT_EQ(patch({{"tiger",{{"aimKeybind","KeyK|KeyK"}}}})->status,400);
    const auto path=folder/"nolimit.settings.json";
    Json legacy;
    {std::ifstream input(path);input>>legacy;}
    legacy["tiger"]["clickHoldMs"]=250;
    legacy["tiger"]["clickActivation"]=0;
    {std::ofstream output(path);output<<legacy;}
    start(true,true);
    const auto settings=Json::parse(client->Get("/api/state")->body)["settings"]["tiger"];
    EXPECT_EQ(settings["aimKeybind"],"KeyK|MouseBack");
    EXPECT_EQ(settings["secondAimKeybind"],"MouseRight|KeyP");
    EXPECT_EQ(settings["clickManagementEnabled"],true);
    EXPECT_EQ(settings["clickButton"],3);
    EXPECT_EQ(settings["clickDelayMs"],120);
    EXPECT_EQ(settings["clickDelayVariationMs"],30);
    EXPECT_EQ(settings["clickTarget"],2);
    EXPECT_EQ(settings["clickTapOnEntry"],true);
    EXPECT_EQ(settings["clickAimAssist"],true);
    EXPECT_EQ(settings["clickCenterOnly"],true);
    EXPECT_EQ(settings["clickCenterPercent"],60);
    EXPECT_FALSE(settings.contains("clickHoldMs"));
    EXPECT_FALSE(settings.contains("clickActivation"));
}
TEST_F(WebTest, UploadStoresOnlyInsideManagedModelFolder) {
    const std::string content="local test file";
    auto response=client->Post("/api/model",httplib::Headers{{"X-NoLimit-Token",csrf}},content,"application/octet-stream");
    ASSERT_TRUE(response);ASSERT_EQ(response->status,200);
    const auto relative=std::filesystem::path(Json::parse(response->body).at("path").get<std::string>());
    EXPECT_EQ(relative.parent_path(),std::filesystem::path("models"));
    EXPECT_EQ(relative.extension(),".onnx");
    std::ifstream file(folder/relative,std::ios::binary);const std::string saved((std::istreambuf_iterator<char>(file)),{});
    EXPECT_EQ(saved,content);
}
TEST_F(WebTest, QueuesNativeActionsOnce) {
    auto result=client->Post("/api/action",httplib::Headers{{"X-NoLimit-Token",csrf}},"{\"action\":\"reload\"}","application/json");
    ASSERT_TRUE(result);EXPECT_EQ(result->status,200);EXPECT_TRUE(web->take_reload());EXPECT_FALSE(web->take_reload());
    result=client->Post("/api/action",httplib::Headers{{"X-NoLimit-Token",csrf}},"{\"action\":\"quit\"}","application/json");
    ASSERT_TRUE(result);EXPECT_EQ(result->status,200);EXPECT_TRUE(web->take_quit());EXPECT_FALSE(web->take_quit());
}
TEST(WebVisuals, RainbowWrapsAndPreservesOpacity) {
    ui::BoxAppearance style;style.rainbow=true;style.speed=1;style.color.a=.4F;
    auto c=ui::color_at(style,0);EXPECT_FLOAT_EQ(c.r,1);EXPECT_FLOAT_EQ(c.g,0);
    c=ui::color_at(style,1.0/3);EXPECT_NEAR(c.g,1,1e-6);EXPECT_NEAR(c.r,0,1e-6);EXPECT_FLOAT_EQ(c.a,.4F);
    c=ui::color_at(style,1);EXPECT_FLOAT_EQ(c.r,1);EXPECT_FLOAT_EQ(c.g,0);
}
TEST(WebVisuals, NativeRendererDrawsCornersAndTransparentFill) {
    ComApartment apartment;renderer::Window window(640,480);renderer::Renderer renderer(window.handle(),true);
    ASSERT_TRUE(renderer.begin_frame());
    nolimit::Rectangle rectangle{{100,100,100,100},{0,1,0,1},2,true};
    renderer.draw_rectangles({&rectangle,1});
    EXPECT_EQ(renderer.read_pixel(100,100)[1],255);
    EXPECT_EQ(renderer.read_pixel(150,100)[3],0);
    EXPECT_EQ(renderer.read_pixel(150,150)[3],0);
    ASSERT_TRUE(renderer.begin_frame());rectangle.filled=true;rectangle.fill_opacity=.2F;
    renderer.draw_rectangles({&rectangle,1});
    const auto center=renderer.read_pixel(150,150);
    EXPECT_NEAR(center[1],51,1);EXPECT_NEAR(center[3],51,1);
    EXPECT_EQ(renderer.read_pixel(100,100)[3],255);
}
}

TEST_F(WebTest, MakcuTestAllowsEnabledAimAndPreservesConcurrentPreferenceChanges) {
    ASSERT_EQ(patch({{"tiger",{{"enabled",true}}}})->status,200);
    auto pending=std::async(std::launch::async,[address=web->url(),token=csrf] {
        httplib::Client requester(address);requester.set_read_timeout(5,0);
        return requester.Post("/api/makcu/test",httplib::Headers{{"X-NoLimit-Token",token}},
            R"({"port":"NOLIMIT_TEST_NO_SUCH_PORT"})","application/json");
    });
    const auto deadline=Clock::now()+std::chrono::seconds(1);
    while(!web->input_pause_requested() && Clock::now()<deadline)std::this_thread::sleep_for(std::chrono::milliseconds(1));
    EXPECT_TRUE(web->input_pause_requested());
    auto duplicate=client->Post("/api/makcu/test",httplib::Headers{{"X-NoLimit-Token",csrf}},"{}","application/json");
    ASSERT_TRUE(duplicate);EXPECT_EQ(duplicate->status,409);
    ASSERT_EQ(patch({{"tiger",{{"enabled",false}}},{"boxes",{{"width",2.5}}}})->status,200);
    web->acknowledge_input_pause();
    auto result=pending.get();ASSERT_TRUE(result);EXPECT_EQ(result->status,503); // nonexistent port, never sends movement
    EXPECT_EQ(result->body.find("Pause du moteur"),std::string::npos);
    EXPECT_FALSE(web->input_pause_requested());
    auto state=Json::parse(client->Get("/api/state")->body);
    EXPECT_EQ(state["settings"]["tiger"]["enabled"],false);
    EXPECT_EQ(state["settings"]["boxes"]["width"],2.5);
    EXPECT_EQ(state["telemetry"]["aimPaused"],false);
}
TEST_F(WebTest, MakcuTestWithoutRenderAcknowledgementSendsNothingAndReleasesPause) {
    ASSERT_EQ(patch({{"tiger",{{"enabled",true}}}})->status,200);
    auto response=client->Post("/api/makcu/test",httplib::Headers{{"X-NoLimit-Token",csrf}},"{}","application/json");
    ASSERT_TRUE(response);EXPECT_EQ(response->status,503);
    EXPECT_NE(response->body.find("Pause du moteur"),std::string::npos);
    EXPECT_FALSE(web->input_pause_requested());
    EXPECT_EQ(Json::parse(client->Get("/api/state")->body)["settings"]["tiger"]["enabled"],true);
}
TEST_F(WebTest, PersistsFovAndTrackingWithValidation) {
    start(false,true);
    auto response=patch({{"fov",{{"enabled",true},{"radius",250},{"width",2.5},{"color","#ff8800"},{"opacity",.4}}},
        {"detection",{{"tracking",true},{"predictionMs",30},{"staleMs",100}}}});
    ASSERT_TRUE(response);ASSERT_EQ(response->status,200);start(true,true);
    auto result=client->Get("/api/state");ASSERT_TRUE(result);const auto data=Json::parse(result->body);
    EXPECT_EQ(data["settings"]["fov"]["radius"],250);EXPECT_EQ(data["settings"]["fov"]["enabled"],true);
    EXPECT_EQ(data["settings"]["detection"]["predictionMs"],30);
    response=patch({{"fov",{{"radius",-1}}}});ASSERT_TRUE(response);EXPECT_EQ(response->status,400);
}
TEST(OverlayFov, CenteredGpuCircleHasTransparentInterior) {
    ComApartment com;renderer::Window window(320,240);renderer::Renderer renderer(window.handle(),true);
    ui::Overlay overlay(window,renderer);ui::Controls controls;controls.show_fps=false;controls.fov_enabled=true;
    controls.fov_radius=40;controls.fov_thickness=3;controls.fov_color={0,1,0,1};
    ASSERT_TRUE(renderer.begin_frame());ui::OverlayState state;overlay.draw(state,controls);overlay.submit();
    const auto cx=renderer.width()/2,cy=renderer.height()/2;
    EXPECT_EQ(renderer.read_pixel(cx,cy)[3],0);
    const auto edge=renderer.read_pixel(cx+39,cy);EXPECT_GT(edge[1],150);EXPECT_GT(edge[3],150);
    EXPECT_EQ(renderer.read_pixel(cx+46,cy)[3],0);
}
TEST_F(WebTest, WorkshopSelectsFormatAndHeadClassAtomicallyWithoutPretendingActive) {
    std::filesystem::create_directories(folder/"models");std::ofstream(folder/"models"/"test.onnx")<<"fixture";
    std::ofstream(folder/"models"/"catalog.json")<<R"({"models":[{"id":"test","name":"Robrun test","path":"models/test.onnx","format":0,"headClass":1}]})";
    auto list=client->Get("/api/models");ASSERT_TRUE(list);ASSERT_EQ(list->status,200);
    EXPECT_EQ(Json::parse(list->body)["models"][0]["available"],true);
    auto response=client->Post("/api/models/select",httplib::Headers{{"X-NoLimit-Token",csrf}},R"({"id":"test"})","application/json");
    ASSERT_TRUE(response);ASSERT_EQ(response->status,200);
    auto state=client->Get("/api/state");ASSERT_TRUE(state);const auto data=Json::parse(state->body);
    EXPECT_EQ(data["settings"]["detection"]["format"],0);EXPECT_EQ(data["settings"]["heads"]["classId"],1);
    EXPECT_EQ(data["telemetry"]["activeModel"],"");EXPECT_EQ(data["telemetry"]["modelState"],"unloaded");
}
