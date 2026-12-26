#pragma once

namespace nolimit::aiming {
// Plain configuration shared by the controller, application and UI adapters.
// The historical JSON section is still named "tiger" to preserve saved settings.
// AimBuddy consumes enabled, bindings, target_head, mouse_sensitivity, camera_gain,
// flick_speed, humanization_enabled/humanization_ramp_ms, detection_area, aim_boundary,
// fov_radius, sticky_aim/sticky_grace
// and aim_tolerance/aim_tolerance_head. Other fields are serialized legacy data,
// not an additional movement pipeline. See src/third_party/aimbuddy/README.md.
struct AimSettings {
    bool enabled{false};
    bool inner_box_enabled{false};
    int inner_box_width_pct{100};
    bool inner_box_debug{false};
    bool strafe_compensation{false};
    bool strafe_inverted{false};
    float strafe_intensity{0.5F};
    bool finish_brief_acquisition{false};
    bool humanization_enabled{true};
    int humanization_ramp_ms{60}; // optional acquisition speed envelope, never a reaction delay
    bool bezier_enabled{true}, tremor_enabled{false}, motion_smoothing_enabled{true}, transitions_enabled{true};
    float bezier_curvature{0.04F}, tremor_amplitude_px{0.15F}, tremor_frequency_hz{9.F};
    int bezier_duration_ms{120}, motion_smoothing_ms{2}, transition_ms{30};
    bool recoil_enabled{false};
    float recoil_vertical_speed{30.F}, recoil_horizontal_speed{0.F} /* legacy saved value, no fixed lateral drift */, recoil_humanization{.15F};
    int recoil_left_limit{2}, recoil_right_limit{2};
    float recoil_lateral_hz{2.F};
    int recoil_smoothing_ms{8}, recoil_acceleration_ms{100}, recoil_delay_ms{0};
    bool auto_fire{false};
    bool click_management_enabled{false};
    int click_button{}, click_delay_ms{}, click_delay_variation_ms{};
    int click_target{}; // Any/body/head.
    bool click_tap_on_entry{false};
    bool click_aim_assist{false};
    bool click_center_only{false};
    int click_center_percent{50};
    bool auto_body_in_fov{false};
    int aim_class_filter{-1}; // -1 all, -2 CT, -3 T, otherwise a model class.
    bool target_head{false};
    bool track_target{false};     // legacy serialized field; not an active control
    float aim_fov_degrees{30.0F}; // legacy; fov_radius is the active pixel limit
    float reaction_time_ms{100.0F};
    float skill_level{0.7F};
    float prediction_ticks{0.0F}; // legacy unit: fixed 1/60 second
    bool prediction_enabled{false};
    int aim_key{0};           // legacy; the assigned bindings below control activation
    float smoothing{0.0F};    // 0–100, applied by MotionOutput
    float hipfire_fov{30.0F}; // legacy serialized fields retained for compatibility
    float ads_fov{15.0F};
    bool ads_mode{false};
    float hitbox_padding{0.0F};

    bool sticky_aim{false};
    bool precise_lock{false};
    bool prefer_reticle_target{true};
    bool fast_handoff{true};
    int sticky_threshold{20}; // association radius in pixels
    int sticky_grace{150};    // retain a missed detection for at most this many ms

    int mouse_method{1};           // MAKCU serial output
    int movement_path{2};          // legacy; the current controller uses its automatic profile
    float mouse_sensitivity{1.0F}; // response rate 0–2; never an output-distance multiplier
    int mouse_jitter{0};           // position-noise amplitude, pixels
    int tremor_strength{50};       // 0–100 percent
    int flick_speed{70};           // duration and speed-limit control, 0–100
    int speed_ceiling{3200};
    int response_pct{100};
    int travel_pct{100};
    int pacing_pct{100};
    int ramp_exponent{100};
    int aim_tolerance{0};          // dead zone for body targets, pixels
    int aim_tolerance_head{0};     // dead zone for head targets, pixels
    int head_height_pct{50};       // 0=top, 100=bottom of a measured head box
    int head_aim_boundary{0};      // 0=top, 1=center, 2=bottom — position inside head box

    char makcu_port[16]{"Auto"};
    char aim_keybind[96]{};
    char second_aim_keybind[96]{"MouseRight"};
    int detection_area{1}; // 0=mouse, 1=FOV center, 2=confidence, 3=disabled
    int aim_boundary{0};   // 0=top, 1=center, 2=bottom
    bool secondary_fov_enabled{false};
    int secondary_fov_radius{280};
    int fov_radius{180};   // copied from the overlay's FOV radius, pixels

    bool x_offset_pct_enabled{false};
    bool y_offset_pct_enabled{false};
    int x_offset{0};
    int y_offset{0};
    int x_offset_pct{50};
    int y_offset_pct{50};

    // FOV snap system. These controls apply only to detection_area == 1.
    // snap_strength: 0-100, how aggressively the first frame closes the error.
    // snap_smoothing: 0-100, light first-order tail on the snap output.
    // camera_gain: screen pixels moved per raw mouse count in the game.
    int snap_strength{100};
    int snap_smoothing{0};
    float camera_gain{2.0F};
};
} // namespace nolimit::aiming
