cmake_minimum_required(VERSION 3.25)
project(NoLimit VERSION 0.1.0 LANGUAGES CXX)
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "NoLimit requires native Windows x64.")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
include(CTest)
find_package(imgui CONFIG REQUIRED)
find_package(httplib CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(onnxruntime CONFIG REQUIRED)

add_library(nolimit_options INTERFACE)
target_compile_definitions(nolimit_options INTERFACE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)
if(MSVC)
  target_compile_options(nolimit_options INTERFACE /W4 /permissive- /EHsc /utf-8 /Zc:__cplusplus)
else()
  target_compile_options(nolimit_options INTERFACE -Wall -Wextra -Wpedantic)
endif()
add_library(nolimit_core INTERFACE)
target_include_directories(nolimit_core INTERFACE src/native/include)
target_link_libraries(nolimit_core INTERFACE nolimit_options)
add_library(aimbuddy_core STATIC
  src/third_party/aimbuddy/core/tracker.cpp
  src/third_party/aimbuddy/core/aim_controller.cpp
  src/third_party/aimbuddy/core/global_motion.cpp
  src/third_party/aimbuddy/core/camera_motion.cpp
  src/third_party/aimbuddy/core/response_estimator.cpp)
target_include_directories(aimbuddy_core PUBLIC src/third_party/aimbuddy/core)
target_link_libraries(aimbuddy_core PRIVATE nolimit_options)
add_library(nolimit_aiming src/native/Aiming/AimingEngine.cpp src/native/Aiming/AimController.cpp src/native/Aiming/Makcu.cpp)
target_link_libraries(nolimit_aiming PUBLIC nolimit_core PRIVATE aimbuddy_core user32 gdi32 setupapi advapi32)
if(MINGW)
  # Large atomic settings require GCC's support library. Link it statically
  # so the portable application does not gain another runtime DLL.
  execute_process(COMMAND "${CMAKE_CXX_COMPILER}" -print-file-name=libatomic.a
    OUTPUT_VARIABLE nolimit_atomic_library OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
  if(NOT EXISTS "${nolimit_atomic_library}")
    message(FATAL_ERROR "MinGW libatomic.a is required for the settings snapshot.")
  endif()
  target_link_libraries(nolimit_aiming PRIVATE "${nolimit_atomic_library}")
endif()
add_library(nolimit_profiling src/native/Profiling/Metrics.cpp)
target_link_libraries(nolimit_profiling PUBLIC nolimit_core PRIVATE psapi dxgi)
add_library(nolimit_capture src/native/Capture/Sources.cpp src/native/Capture/DesktopSource.cpp)
target_link_libraries(nolimit_capture PUBLIC nolimit_core PRIVATE d3d11 dxgi windowscodecs mfplat mfreadwrite mfuuid ole32 propsys)
add_library(nolimit_inference src/native/Inference/Detector.cpp src/native/Inference/YoloDetector.cpp src/native/Inference/YoloProcessing.cpp)
target_link_libraries(nolimit_inference PUBLIC nolimit_core PRIVATE onnxruntime::onnxruntime)
add_library(nolimit_renderer src/native/Renderer/Renderer.cpp src/native/Renderer/Window.cpp src/native/Renderer/Displays.cpp)
target_link_libraries(nolimit_renderer PUBLIC nolimit_core PRIVATE d3d11 dxgi dcomp user32)
add_library(nolimit_ui src/native/UI/Overlay.cpp src/native/UI/Controls.cpp src/native/UI/SettingsJson.cpp src/native/UI/WebControl.cpp)
target_link_libraries(nolimit_ui PUBLIC nolimit_core PRIVATE nolimit_renderer nolimit_profiling nolimit_aiming imgui::imgui httplib::httplib nlohmann_json::nlohmann_json d3dcompiler dwmapi ws2_32 bcrypt shell32)
add_library(nolimit_app src/native/App/Pipeline.cpp src/native/App/SceneMotion.cpp)
target_link_libraries(nolimit_app PUBLIC nolimit_capture nolimit_inference nolimit_profiling PRIVATE aimbuddy_core)
add_executable(NoLimit WIN32 src/native/App/Main.cpp)
target_link_libraries(NoLimit PRIVATE nolimit_app nolimit_renderer nolimit_ui nlohmann_json::nlohmann_json spdlog::spdlog shell32 advapi32 ole32)
if(MINGW)
  target_link_options(NoLimit PRIVATE -municode)
endif()
add_custom_command(TARGET NoLimit POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/src/assets/demo.json" "$<TARGET_FILE_DIR:NoLimit>/demo.json"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/src/assets/demo.bmp" "$<TARGET_FILE_DIR:NoLimit>/demo.bmp")
if(BUILD_TESTING)
  find_package(GTest CONFIG REQUIRED)
  find_program(NOLIMIT_NODE_EXECUTABLE NAMES node)
  if(NOLIMIT_NODE_EXECUTABLE)
    add_test(NAME web_script_syntax COMMAND "${NOLIMIT_NODE_EXECUTABLE}" --check "${CMAKE_SOURCE_DIR}/src/web/app.js")
    add_test(NAME web_component_syntax COMMAND "${NOLIMIT_NODE_EXECUTABLE}" --check "${CMAKE_SOURCE_DIR}/src/web/components.js")
    add_test(NAME web_keybind_syntax COMMAND "${NOLIMIT_NODE_EXECUTABLE}" --check "${CMAKE_SOURCE_DIR}/src/web/keybinds.js")
  endif()
  add_executable(NoLimitTests dev/tests/Tests.cpp dev/tests/WebTests.cpp dev/tests/PerformanceTests.cpp dev/tests/BindingsTests.cpp dev/tests/AimControllerTests.cpp)
  target_link_libraries(NoLimitTests PRIVATE nolimit_app nolimit_renderer nlohmann_json::nlohmann_json GTest::gtest_main nolimit_ui httplib::httplib ole32)
  target_compile_definitions(NoLimitTests PRIVATE NOLIMIT_ASSETS_DIR=L"${CMAKE_SOURCE_DIR}/src/assets")
  include(GoogleTest)
  gtest_discover_tests(NoLimitTests DISCOVERY_TIMEOUT 30 PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)
  add_test(NAME application_smoke COMMAND NoLimit --windowed --demo --smoke-test --frames 120)
  add_test(NAME application_overlay_smoke COMMAND NoLimit --overlay --demo --smoke-test --frames 120 --report overlay-smoke-report.json)
  set_tests_properties(application_smoke application_overlay_smoke PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)
endif()
install(TARGETS NoLimit RUNTIME DESTINATION bin)
install(FILES src/assets/demo.json src/assets/demo.bmp DESTINATION bin)

if(MINGW)
  get_filename_component(_mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
  foreach(_target IN ITEMS NoLimit NoLimitTests)
    if(TARGET ${_target})
      foreach(_dll IN ITEMS libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll)
        add_custom_command(TARGET ${_target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${_mingw_bin}/${_dll}" "$<TARGET_FILE_DIR:${_target}>")
      endforeach()
    endif()
  endforeach()
endif()
add_executable(NoLimitGenerateVideo EXCLUDE_FROM_ALL dev/tools/GenerateVideo.cpp)
target_link_libraries(NoLimitGenerateVideo PRIVATE nolimit_core mfplat mfreadwrite mfuuid ole32)
if(MINGW)
  target_link_options(NoLimitGenerateVideo PRIVATE -municode)
endif()

# DirectML is delay-loaded by ORT and must be deployed explicitly.
foreach(_target IN ITEMS NoLimit NoLimitTests)
  if(TARGET ${_target})
    add_custom_command(TARGET ${_target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin/DirectML.dll" "$<TARGET_FILE_DIR:${_target}>")
  endif()
endforeach()
if(EXISTS "${CMAKE_SOURCE_DIR}/models/fortnite.onnx")
  add_custom_command(TARGET NoLimit POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:NoLimit>/models"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/models/fortnite.onnx" "$<TARGET_FILE_DIR:NoLimit>/models/fortnite.onnx")
endif()
if(BUILD_TESTING AND EXISTS "${CMAKE_SOURCE_DIR}/models/fortnite.onnx")
  target_compile_definitions(NoLimitTests PRIVATE NOLIMIT_TEST_MODEL=L"${CMAKE_SOURCE_DIR}/models/fortnite.onnx")
  add_test(NAME supplied_model_cpu COMMAND NoLimit --windowed --source "${CMAKE_SOURCE_DIR}/src/assets/demo.bmp"
    --model "${CMAKE_SOURCE_DIR}/models/fortnite.onnx" --format yolov5 --cpu --smoke-test --frames 240 --report model-cpu-report.json)
  add_test(NAME supplied_model_live_gpu COMMAND NoLimit --overlay --screen
    --model "${CMAKE_SOURCE_DIR}/models/fortnite.onnx" --format yolov5 --smoke-test --frames 480 --report screen-model-report.json)
  set_tests_properties(supplied_model_cpu supplied_model_live_gpu PROPERTIES TIMEOUT 60 RUN_SERIAL TRUE)
endif()
# The default build publishes the runnable application at the project root.
add_custom_target(NoLimitRoot ALL
  COMMAND ${CMAKE_COMMAND} "-DBINARY_DIR=$<TARGET_FILE_DIR:NoLimit>" "-DROOT_DIR=${CMAKE_SOURCE_DIR}"
    -P "${CMAKE_SOURCE_DIR}/dev/cmake/PublishRoot.cmake"
  DEPENDS NoLimit NoLimitLauncher
  VERBATIM)

add_custom_command(TARGET NoLimit POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/src/web" "$<TARGET_FILE_DIR:NoLimit>/web")
install(DIRECTORY src/web DESTINATION bin)
# Keep browser assets current even when no C++ source needs recompilation.
add_custom_target(NoLimitWebAssets ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/src/web" "$<TARGET_FILE_DIR:NoLimit>/web"
  DEPENDS NoLimit
  VERBATIM)
add_dependencies(NoLimitRoot NoLimitWebAssets)
add_custom_target(NoLimitModelAssets ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:NoLimit>/models"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/models/catalog.json" "$<TARGET_FILE_DIR:NoLimit>/models/catalog.json"
  DEPENDS NoLimit VERBATIM)
file(GLOB deployed_models CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/models/*.onnx")
foreach(model_file IN LISTS deployed_models)
  add_custom_command(TARGET NoLimitModelAssets POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${model_file}" "$<TARGET_FILE_DIR:NoLimit>/models/")
endforeach()
add_dependencies(NoLimitRoot NoLimitModelAssets)
add_executable(NoLimitBenchmark EXCLUDE_FROM_ALL dev/tools/Benchmark.cpp)
target_link_libraries(NoLimitBenchmark PRIVATE nolimit_app nlohmann_json::nlohmann_json ole32)
if(MINGW)
  target_link_options(NoLimitBenchmark PRIVATE -municode)
endif()

add_executable(NoLimitLauncher WIN32 src/native/App/Launcher.cpp)
target_link_libraries(NoLimitLauncher PRIVATE user32)
if(MINGW)
  target_link_options(NoLimitLauncher PRIVATE -municode -static)
elseif(MSVC)
  set_property(TARGET NoLimitLauncher PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
if(BUILD_TESTING)
  add_test(NAME packaged_launcher_smoke COMMAND "${CMAKE_SOURCE_DIR}/NoLimit.exe"
    --windowed --demo --smoke-test --frames 20 --web-port 0
    --report "${CMAKE_BINARY_DIR}/packaged-launcher-report.json")
  set_tests_properties(packaged_launcher_smoke PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)
endif()

if(BUILD_TESTING)
  add_executable(NoLimitLandingBenchmark dev/tools/LandingBenchmark.cpp)
  target_link_libraries(NoLimitLandingBenchmark PRIVATE nolimit_app nolimit_aiming)
  add_test(NAME landing_closed_loop_simulation COMMAND NoLimitLandingBenchmark --verify)
  set_tests_properties(landing_closed_loop_simulation PROPERTIES TIMEOUT 20)
  add_test(NAME landing_humanized_simulation COMMAND NoLimitLandingBenchmark --verify --humanized)
  set_tests_properties(landing_humanized_simulation PROPERTIES TIMEOUT 20)
  add_test(NAME landing_effects_simulation COMMAND NoLimitLandingBenchmark --verify --effects)
  set_tests_properties(landing_effects_simulation PROPERTIES TIMEOUT 20)
endif()

if(BUILD_TESTING AND EXISTS "${CMAKE_SOURCE_DIR}/models/Kovaaks.onnx")
  target_compile_definitions(NoLimitTests PRIVATE NOLIMIT_TEST_KOVAAKS="${CMAKE_SOURCE_DIR}/models/Kovaaks.onnx")
endif()
