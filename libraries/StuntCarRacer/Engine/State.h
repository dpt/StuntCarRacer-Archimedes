/**
 * State.h
 *
 * This file is part of "Stunt Car Racer in C".
 *
 * This project recreates the Commodore Amiga version of the racing game
 * "Stunt Car Racer" in portable C code. It is free software provided without
 * warranty in the interests of education and software preservation.
 *
 * The original game and design is copyright (c) 1989 Geoff Crammond.
 * The recreated version is copyright (c) 2026-2027 David Thomas.
 */

/* Notes
 *
 * Everything that belongs to one game. Each routine that needs it takes a
 * pointer to it, so several games can exist at once. What they share is made
 * from the original's data by maths_init() and load_graphics(), and does not
 * change after that.
 *
 * In STATE, names and offsets are those of the original program, so that tests
 * can copy values between the two. Every value is held in an int: signed words
 * are always sign-extended, and unsigned words and bytes always zero-extended.
 * Flags use bit 7 of a byte, as in the original.
 */

#ifndef STUNTCARRACER_STATE_H
#define STUNTCARRACER_STATE_H

#include "C99/Types.h"

#include "StuntCarRacer/StuntCarRacer.h"

#include "StuntCarRacer/Engine/Maths.h"

/* ----------------------------------------------------------------------- */

/* X(kind, name, offset, count): kind is L (signed 32-bit), W (signed 16-bit),
 * U (unsigned 16-bit) or B (unsigned 8-bit).
 *
 * Wheel arrays are in the order front left, front right, rear.
 * Vectors are in the order x, y, z.
 *
 * The large arrays are last, because an ARM load reaches only 4K from its
 * base. */
#define STATE(X) \
  X(U, sample_grind_period,                0x0cfe2, 1) \
  X(B, sample_impact_volume,               0x0d005, 1) \
  X(B, audio_sample4_volume,               0x0d015, 1) \
  X(U, sample_ground_collision_period,     0x0d032, 1) \
  X(B, gas_input_intensity_value,          0x0d3fa, 1) \
  X(B, gas_input_accumulator_value,        0x0d3fb, 1) \
  X(B, ai_base_speed_high,                 0x0d3fc, 1) \
  X(B, ai_base_speed_low,                  0x0d3fd, 1) \
  X(B, fuel_consumption_rate,              0x0d3fe, 1) \
  X(B, track_width_multiplier,             0x0d401, 1) \
  X(B, track_view_offset_x,                0x0d404, 1) \
  X(B, track_view_offset_y,                0x0d406, 1) \
  X(B, sub_grid_offset_x,                  0x0d407, 1) \
  X(B, sub_grid_offset_z,                  0x0d409, 1) \
  X(W, track_progression_byte,             0x0d40a, 1) \
  X(W, opponent_sub_segment_progress,      0x0d40c, 1) \
  X(W, track_progression_offset,           0x0d40e, 1) \
  X(W, forward_road_position,              0x0d410, 1) /* lbW00D410 */ \
  X(B, player_segment_index,               0x0d41c, 1) \
  X(B, opponent_segment_index,             0x0d41d, 1) \
  X(B, lap_crossing_detection_flag,        0x0d41e, 2) \
  X(B, lap_counter,                        0x0d420, 2) /* player1LapCounter */ \
  /* low byte: cameraGridOffsetXLow */ \
  X(W, base_coordinate_x,                  0x0d422, 1) \
  /* low byte: cameraGridOffsetZLow */ \
  X(W, base_coordinate_y,                  0x0d426, 1) \
  X(B, camera_grid_offset_x_high,          0x0d42e, 1) \
  X(B, camera_grid_offset_z_high,          0x0d432, 1) \
  X(B, opponent_speed_fractional,          0x0d43c, 1) \
  X(B, fuel_consumption_timer,             0x0d43d, 1) \
  X(B, draw_bridge_active,                 0x0d43f, 1) \
  X(B, restart_timer_countdown,            0x0d441, 1) \
  X(B, frames_to_process,                  0x0d442, 1) \
  X(B, ai_enabled,                         0x0d444, 1) \
  X(B, boundary_collision_direction_flag,  0x0d445, 1) \
  X(B, collision_active_flag,              0x0d446, 1) \
  X(B, input_state_flags,                  0x0d447, 1) \
  X(B, segment_steering_flags,             0x0d44d, 1) \
  X(B, accumulated_force,                  0x0d44f, 3) \
  X(B, damage_accumulation_active,         0x0d454, 1) \
  X(B, accumulated_car_damage,             0x0d455, 1) \
  X(B, high_compression_frame_count,       0x0d456, 1) \
  X(B, segment_depth_counter,              0x0d458, 1) \
  X(B, track_segment_limit_doubled,        0x0d459, 1) \
  X(B, max_segment_index_doubled,          0x0d45a, 1) \
  X(B, track_direction_multiplier,         0x0d45d, 1) \
  X(B, rendering_loop_index,               0x0d460, 1) \
  X(B, shown_division,                     0x0d45f, 1) /* displayTrackID */ \
  X(B, boost_active_flag,                  0x0d462, 1) \
  X(B, wheel_out_of_lateral_bounds_flag,   0x0d465, 1) \
  X(B, flame_animation_frame,              0x0d469, 1) \
  X(B, track_mode_parameter,               0x0d46a, 1) \
  X(B, blink_countdown_timer,              0x0d46c, 1) \
  X(B, frame_buffer_sync_mask,             0x0d46f, 1) \
  X(B, race_active_flag,                   0x0d470, 1) \
  X(B, draw_bridge_update_flag,            0x0d471, 1) \
  X(B, frame_processing_flag,              0x0d472, 1) \
  X(B, major_impact_cooldown_timer,        0x0d473, 1) \
  X(B, crash_recovery_timer,               0x0d474, 1) \
  X(B, race_completion_check_flag,         0x0d475, 1) \
  X(B, geometry_format_flag,               0x0d479, 1) \
  X(B, segment_orientation_primary,        0x0d47b, 1) \
  X(B, hard_impact_count,                  0x0d47d, 1) \
  X(B, wheel_movement_active,              0x0d47e, 1) \
  X(B, current_segment_index,              0x0d485, 1) \
  X(B, track_geometry_type_index,          0x0d486, 1) \
  X(B, blink_flag,                         0x0d488, 1) \
  X(B, game_message_active_flag,           0x0d48e, 1) \
  X(B, max_boost_fuel,                     0x0d495, 1) \
  X(B, track_segment_limit,                0x0d497, 1) \
  X(B, max_segment_index,                  0x0d498, 1) \
  X(B, max_laps_for_race,                  0x0d499, 1) \
  X(B, rendering_order_mode,               0x0d49a, 1) \
  X(B, last_valid_segment_index,           0x0d49b, 1) \
  X(B, off_track_state_flags,              0x0d49c, 1) \
  X(B, ai_pattern_control_flags,           0x0d49d, 1) \
  X(B, prev_segment_depth_counter,         0x0d49e, 1) \
  X(B, prev_track_progression_offset,      0x0d49f, 1) \
  X(B, player_lateral_position,            0x0d4a1, 1) \
  X(B, segment_data_index_scaled,          0x0d4a3, 1) \
  X(B, pause_state,                        0x0d4a4, 1) \
  X(B, opponent_rear_segment,              0x0d4a6, 1) /* lbB00D4A6 */ \
  X(B, opponent_target_lateral_position,   0x0d4a7, 1) \
  X(B, acceleration_state_flag,            0x0d4a8, 1) \
  X(B, frames_since_copperlist_update,     0x0d4a9, 1) \
  X(B, steep_pitch_flag,                   0x0d4ab, 1) /* lbB00D4AB */ \
  X(B, frame_counter,                      0x0d4ac, 1) \
  X(B, race_completion_state,              0x0d4af, 1) \
  X(B, draw_bridge_animation_phase,        0x0d4b0, 1) \
  X(B, display_flags,                      0x0d4b1, 1) \
  X(B, race_winner_bits,                   0x0d4b2, 1) \
  X(B, race_outcome_flags,                 0x0d4b4, 1) \
  X(B, current_division,                   0x0e2ce, 1) /* 0 is division 4 */ \
  X(B, saved_hole_rendering_position,      0x0d4b5, 1) \
  X(B, target_damage_level,                0x0d4b6, 1) \
  /* set when the opponent is behind */ \
  X(B, opponent_ahead_flag,                0x0d4b8, 1) \
  X(B, curve_smoothing_flag,               0x0d4ba, 1) \
  X(B, ai_movement_override,               0x0d4bd, 1) \
  X(B, opponent_segment_offset1,           0x0d4be, 1) \
  X(B, opponent_segment_offset2,           0x0d4bf, 1) \
  X(B, ai_action_timer,                    0x0d4c0, 1) \
  X(B, roll_transition_flag,               0x0d4c1, 1) \
  X(B, ai_pattern_offset,                  0x0d4c2, 1) \
  X(B, opponent_collision_timer,           0x0d4c3, 1) \
  X(B, race_start_complete,                0x0d4c4, 1) \
  X(B, steering_input_direction,           0x0d4c6, 1) \
  X(B, drafting_timer,                     0x0d4c7, 1) \
  X(B, frame_buffer_toggle,                0x0d4c8, 1) \
  X(B, lap_time_display_duration,          0x0d4cc, 1) \
  X(B, frame_throttle_flag,                0x0d4cd, 1) \
  X(B, frame_throttle_accumulator,         0x0d4cf, 1) \
  X(B, off_road_side_flags,                0x0d4d1, 1) \
  X(B, segment_base_steering_offset,       0x0d4d4, 1) \
  X(B, segment_orientation_alternate,      0x0d4d9, 1) \
  X(B, wheel_bounce_phase_accumulator,     0x0d4da, 1) \
  X(B, wheel_rotation_frame,               0x0d4db, 1) \
  X(B, segment_alternate_flag,             0x0d4dc, 1) \
  X(B, wheel_base_height,                  0x0d4dd, 1) \
  X(B, race_start_timer,                   0x0d4df, 1) \
  X(B, track_side_indicator,               0x0d4e1, 1) \
  X(B, wheel_animation_accumulator,        0x0d4e3, 1) \
  X(B, chain_lift_velocity,                0x0d4e9, 1) \
  X(B, chain_vertical_position,            0x0d4ea, 1) \
  X(B, opponent_collision_active,          0x0d4eb, 1) \
  X(B, opponent_lateral_position,          0x0d4ed, 1) \
  X(W, ai_current_speed,                   0x0d4ee, 1) \
  X(W, ai_target_speed,                    0x0d4f0, 1) \
  /* quarter turns, not a height */ \
  X(B, track_height_difference,            0x0d4f2, 1) \
  X(W, engine_pitch_delta,                 0x0d4f4, 1) \
  X(W, camera_height_baseline,             0x0d4fa, 1) \
  X(W, race_start_roll,                    0x0d500, 1) \
  X(W, segment_bezier_offset1,             0x0d50e, 1) \
  X(W, segment_bezier_offset2,             0x0d510, 1) \
  X(W, previous_speed_bar_length,          0x0d520, 1) \
  X(W, lateral_position_out_of_bounds,     0x0d522, 1) \
  X(W, opponent_rear_distance,             0x0d524, 1) /* lbB00D524 */ \
  X(U, visibility_accumulator,             0x0d526, 1) \
  X(U, prev_visibility_accumulator,        0x0d528, 1) \
  X(U, segment_progress_distance,          0x0d52a, 1) \
  X(W, camera_yaw_perspective_offset,      0x0d52e, 1) \
  X(B, camera_rotation_flags,              0x0d530, 1) \
  X(B, reverse_direction_flag,             0x0d532, 1) \
  X(W, engine_pitch_accumulator,           0x0d534, 1) \
  X(U, opponent_distance,                  0x0d538, 1) \
  X(U, max_compression_velocity,           0x0d53a, 1) \
  X(U, steering_scale_factor,              0x0d53c, 1) \
  X(W, player_distance_difference,         0x0d53e, 1) \
  /* low byte: segmentBlendParam */ \
  X(W, forward_position_intermediate,      0x0d540, 1) \
  X(W, viewport_center_y,                  0x0d542, 1) \
  X(B, track_direction_inversion_flag,     0x0d544, 1) \
  X(B, segment_slope_flags,                0x0d54a, 1) \
  X(B, lateral_track_position,             0x0d54d, 1) \
  X(W, offset_from_road_center,            0x0d55a, 1) \
  X(W, lateral_road_position,              0x0d55c, 1) \
  X(W, track_surface_height,               0x0d55e, 1) \
  X(U, wheel_speed,                        0x0d560, 1) \
  X(U, primary_geometry_offset,            0x0d58c, 1) \
  X(U, alternate_geometry_offset,          0x0d590, 1) \
  X(L, track_surface,                      0x0d594, 3) \
  /* byte 2: postWreckStateFlag */ \
  X(L, track_offset_adjustment,            0x0d5a0, 1) \
  X(L, wheel_height,                       0x0d5a4, 3) \
  X(L, suspension_travel,                  0x0d5b0, 3) \
  X(U, geometry_database_offset,           0x0d5bc, 1) \
  X(W, car_height_position,                0x0d5d0, 1) \
  X(L, camera_world,                       0x0d5d8, 3) \
  X(W, camera_angle,                       0x0d5e4, 3) \
  X(W, world_speed,                        0x0d5ea, 3) \
  X(W, rotation_speed,                     0x0d5f0, 3) \
  X(W, world_acceleration,                 0x0d5f6, 3) \
  X(W, angular_acceleration,               0x0d5fc, 3) \
  X(W, wheel_corner_x,                     0x0d602, 3) \
  X(W, wheel_corner_y,                     0x0d608, 3) \
  X(W, base_target_roll,                   0x0d60e, 1) \
  X(W, base_roll_angle,                    0x0d610, 1) \
  X(W, additional_yaw_offset,              0x0d612, 1) \
  X(W, clamped_suspension,                 0x0d614, 3) \
  X(W, previous_suspension,                0x0d61a, 3) \
  X(W, suspension_velocity,                0x0d620, 3) \
  X(W, target_pitch_rate,                  0x0d626, 1) \
  X(W, target_roll_rate,                   0x0d628, 1) \
  X(W, gas_output_accumulator_value,       0x0d62a, 1) \
  X(W, car_local_velocity,                 0x0d62c, 3) \
  X(W, adjusted_roll_angle,                0x0d632, 1) \
  X(W, adjusted_pitch_angle,               0x0d634, 1) \
  X(W, adjusted_yaw_angle,                 0x0d636, 1) \
  X(W, average_wheel_velocity,             0x0d638, 1) \
  X(W, transformed_angular_velocity,       0x0d63a, 3) \
  X(W, roll_spring_angle,                  0x0d640, 1) \
  X(W, pitch_spring_angle,                 0x0d642, 1) \
  X(W, yaw_spring_angle,                   0x0d644, 1) \
  X(W, track_yaw_spring_angle,             0x0d646, 1) /* lbW00D646 */ \
  X(W, roll_displacement,                  0x0d648, 1) \
  X(W, pitch_reference_zero,               0x0d64a, 1) \
  X(W, pitch_displacement,                 0x0d64c, 1) \
  X(B, roll_spring_component,              0x0d64e, 1) \
  X(B, pitch_spring_component,             0x0d650, 1) \
  X(B, yaw_spring_component,               0x0d652, 1) \
  X(W, lateral_opponent_collision_force,   0x0d654, 1) \
  X(W, vertical_opponent_collision_force,  0x0d656, 1) \
  X(W, forward_opponent_collision_force,   0x0d658, 1) \
  X(W, segment_target_angle,               0x0d65a, 1) \
  X(W, car_speed_magnitude,                0x0d65c, 1) \
  /* opponentFrontWheelAccel */ \
  X(W, opponent_wheel_acceleration,        0x0d65e, 3) \
  X(W, opponent_wheel_position,            0x0d666, 3) \
  /* opponentFrontWheelHeightPrev */ \
  X(W, opponent_wheel_height,              0x0d66e, 3) \
  X(W, opponent_wheel_velocity,            0x0d676, 3) \
  /* opponentWheelForceTotal */ \
  X(W, opponent_wheel_force,               0x0d67e, 3) \
  X(W, opponent_ground,                    0x0d686, 3) /* boundsMinX */ \
  X(W, opponent_corner,                    0x0d864, 4) /* inputCoordX1 */ \
  X(B, hole_rendering_position,            0x0e2cf, 1) \
  X(B, current_player_context,             0x0e2d0, 1) \
  X(B, num_track_segments,                 0x0e31a, 1) \
  X(B, player_spawn_segment,               0x0e31b, 1) \
  X(B, lap_approach_segment,               0x0e31c, 1) \
  X(B, finish_line_segment_index,          0x0e31d, 1) \
  X(W, start_world_position,               0x0e31e, 1) \
  X(B, boost_fuel_level,                   0x0e320, 1) /* packed decimal */ \
  X(B, selected_track_in_division,         0x0e322, 1) \
  X(B, best_lap_record_holder,             0x0e323, 1) \
  X(B, best_race_record_holder,            0x0e324, 1) \
  X(B, race_winner,                        0x0e325, 1) /* lbB00E325 */ \
  X(B, fastest_driver,                     0x0e326, 1) /* lbB00E326 */ \
  X(B, player1_id,                         0x0e327, 1) \
  X(B, player2_id,                         0x0e328, 1) \
  X(B, opponent_id,                        0x0e329, 1) \
  X(B, track_metadata_buffer,              0x0e32a, 4) \
  X(B, obstacle_count,                     0x0e32e, 1) \
  X(B, track_feature_count,                0x0e32f, 1) \
  X(B, lap_line_segment,                   0x0e332, 1) \
  X(B, current_track_id,                   0x0e333, 1) \
  X(B, current_race_number,                0x0e335, 1) \
  X(B, game_message_mode,                  0x4ff5a, 1) \
  X(B, game_message_index,                 0x4ff5b, 1) \
  X(B, race_series_counter,                0x49567, 1) \
  X(B, additional_player_count,            0x50476, 1) \
  X(B, remaining_races,                    0x50477, 1) \
  X(B, race_count,                         0x50478, 1) \
  X(B, current_player_id,                  0x50479, 1) \
  X(B, race_series_progress,               0x5047b, 1) \
  X(B, selected_division,                  0x5047c, 1) \
  X(B, car_rotation,                       0x5047e, 1) /* lbB05047E */ \
  X(B, creaking_sound_cooldown_timer,      0x52fdb, 1) \
  X(B, impact_sound_cooldown_timer,        0x539b6, 1) \
  X(B, grind_sound_cooldown_timer,         0x539b7, 1) \
  X(L, saved_random_seed1,                 0x54fb8, 1) \
  X(B, saved_random_seed3,                 0x54fbc, 1) \
  X(B, ai_look_ahead_distance,             0x555e0, 1) \
  X(B, ai_cornering_skill,                 0x555e1, 1) \
  X(B, damage_frame_limit,                 0x555e2, 1) \
  X(W, min_boundary_distance,              0x557de, 1) \
  X(B, collision_sound_cooldown,           0x557e0, 1) \
  X(B, damage_bar_vertical_offset,         0x57baa, 1) \
  X(W, right_wheel_height,                 0x5ba76, 1) \
  X(W, left_wheel_height,                  0x5baa6, 1) \
  X(W, track_coordinates_x,                0x0d68e, 16) \
  X(W, track_coordinates_y,                0x0d6ae, 16) \
  X(B, segment_processed_flags,            0x0d6d0, 128) \
  X(W, track_segment_data,                 0x0d770, 122) \
  /* then transformedCoordinates1 and 2 */ \
  X(W, coordinate_lookup_table,            0x0d8b0, 144) \
  X(W, transformed_vertex_bounds,          0x0d9f0, 144) \
  X(W, matrix,                             0x0db30, 36) /* lbL00DB30 */ \
  X(B, track_segment_grid,                 0x0db80, 256) \
  X(U, debris_particle_x_positions,        0x0dc80, 32) \
  X(U, debris_particle_y_positions,        0x0dcc0, 32) \
  X(W, debris_particle_x_velocities,       0x0dd00, 32) \
  X(W, debris_particle_y_velocities,       0x0dd40, 32) \
  X(B, segment_geometry_indices,           0x0ddc0, 100) \
  X(B, segment_alternate_geometry_indices, 0x0de24, 100) \
  X(B, track_segment_coordinates,          0x0de88, 100) \
  X(B, track_segment_properties_table,     0x0deec, 100) \
  X(W, segment_interpolation_point1,       0x0df50, 100) \
  X(W, segment_interpolation_point2,       0x0e018, 100) \
  X(W, segment_world_positions,            0x0e0e0, 100) \
  X(B, obstacle_segment_indices,           0x0e1a8, 32) \
  X(B, obstacle_types,                     0x0e1c8, 32) \
  X(B, track_feature_data,                 0x0e1e8, 32) \
  X(B, lap_minutes,                        0x0e208, 24) /* playerStatsArray */ \
  X(B, lap_seconds,                        0x0e220, 24) /* lapTimeSeconds */ \
  /* lapTimeSubseconds */ \
  X(B, lap_hundredths,                     0x0e238, 24) \
  X(B, segment_visibility_data,            0x0e252, 100) \
  X(B, league_standings,                   0x0e2c2, 12) \
  X(B, ai_skill_levels,                    0x0e2d2, 12) \
  X(B, race_wins,                          0x0e2de, 12) /* playerRaceWins */ \
  /* playerSecondPlaceFinishes, which counts something else */ \
  X(B, fastest_laps,                       0x0e2ea, 12) \
  X(B, races_driven,                       0x0e2f6, 12) \
  X(B, ranking_scores,                     0x0e302, 12) \
  X(B, sorted_standings,                   0x0e30e, 12) \
  X(B, player_hole_positions,              0x0e336, 12) \
  X(B, player_names,                       0x105ab, 192) \
  X(B, driver_cars,                        0x4aa40, 2) /* lbW04AA40 */ \
  /* in menuTextStrings */ \
  X(B, lap_record_name,                    0x50548, 12) \
  /* in menuTextStrings */ \
  X(B, race_record_name,                   0x50555, 12)

#define STATE_1(name)   int name;
#define STATE_2(name)   int name[2];
#define STATE_3(name)   int name[3];
#define STATE_4(name)   int name[4];
#define STATE_12(name)  int name[12];
#define STATE_16(name)  int name[16];
#define STATE_24(name)  int name[24];
#define STATE_32(name)  int name[32];
#define STATE_36(name)  int name[36];
#define STATE_100(name) int name[100];
#define STATE_122(name) int name[122];
#define STATE_128(name) int name[128];
#define STATE_144(name) int name[144];
#define STATE_192(name) int name[192];
#define STATE_256(name) int name[256];
#define STATE_FIELD(kind, name, offset, count) STATE_##count(name)

/* ----------------------------------------------------------------------- */

/* Lines of a section */
enum
{
  LEFT,
  RIGHT,
  LEFT_GROUND,
  RIGHT_GROUND,
  LEFT_POST,
  RIGHT_POST,
  CROSS,
  LINES
};

/**
 * The road from one cross-section to the next. The posts and CROSS are at its
 * far end.
 */
typedef struct road_section
{
  u32 line[LINES]; /* see Scene.h */
  u8  segment;
  u8  colour;      /* of the edges; bit 7 means that none are drawn */
  u8  flags;       /* as in segment_processed_flags */
  u8  steering;    /* segment_steering_flags of the segment */
} road_section_t;

/**
 * The bottom of a part of a shape, with the sides that go up from it.
 */
typedef struct bottom
{
  int y;     /* negative when used */
  int left;  /* place in the ring */
  int right; /* place in the ring, just before left */
} bottom_t;

/**
 * A part of a shape that waits while another is filled.
 */
typedef struct waiting_part
{
  int        y;       /* row, counted from 1 */
  int        left;    /* place in the ring */
  int        right;   /* place in the ring */
  const s16 *right_x; /* next x on the right side */
} waiting_part_t;

#define FIRST_PREVIEW_SECTION 3    /* minimumRenderQueueOffset / 32 */
#define MAX_SECTIONS          52   /* renderCommandQueue */
#define LAST_SECTION          47   /* stop adding here */
#define OPPONENT_LINES        36
#define LINE_WORDS            5000 /* no new lines after this, as originally */
#define LINE_MARGIN           1500 /* lines may run past LINE_WORDS */
#define FAR_WORDS             600
#define MAX_SEGMENTS          100
#define RING_SIZE             128

/* The slopes of the drawbridge, which moves, in the original's data. */
#define DRAWBRIDGE_HEIGHTS 0x11085
#define DRAWBRIDGE_BYTES   0x48
#define DRAWBRIDGE_MARGIN  0x100 /* the original's index can go past them */

#define DRIVERS      12  /* the last is the player */
#define NAME_SIZE    16  /* of which 13 are shown */
#define RECORDS_SIZE 256 /* 16 tracks: name, minutes, seconds, hundredths */

/**
 * What a season starts with, kept so that it can be driven again.
 */
typedef struct season
{
  int is_kept;            /* bufferEncodedFlag */
  int standings[DRIVERS]; /* league_standings */
  int division;           /* current_division */
  int hole_position;      /* hole_rendering_position */
  int context;            /* current_player_context */
} season_t;

#define TYPED_SIZE 12 /* most characters that the player can type */

/**
 * Where the player is in the menus.
 */
typedef struct menu
{
  int  page;                   /* see Menu.c */
  int  selected;               /* line of a menu */
  int  is_several;             /* not just one player */
  int  is_saving;              /* the file page is for saving */
  int  is_promoted;            /* the player goes up at the season's end */
  int  typed;                  /* characters in the name */
  char name[TYPED_SIZE + 1];   /* what the player has typed */
  int  palette;                /* offset in the game data, 0 after a race */
} menu_t;

/**
 * What Scene.c keeps while it makes the lines. Only for use inside it.
 */
typedef struct scene_state
{
  int is_preview;     /* segmentConfigLoadedFlag */
  int depth;          /* perspectiveDepthDivisor */
  int near_height[2]; /* lbW00D434: the cross-section behind the car */
  int last_point;     /* lbB056DC0 */
  int opponent_point; /* previousSegmentOffset / 2, or 0x7f */
  int xo;             /* quadTranslateX, the middle of an axle */
  int yo;             /* quadTranslateY */
  int across_x;       /* viewOffsetX, half an axle */
  int across_y;       /* viewOffsetY */
  int up_x;           /* viewStepX, at right angles to the axle */
  int up_y;           /* viewStepY */
} scene_state_t;

/**
 * What Paint.c keeps while it fills the shapes. Only for use inside it.
 */
typedef struct paint_state
{
  u32           *view;         /* viewportTopAddress */
  u32            colour;       /* in all pixels of a word */
  int            is_car;       /* trackRenderingEnableFlag */
  int            trim;         /* trackColorIndex1 */
  int            side;         /* trackColorIndex2 */
  int            is_plain;     /* segmentRenderingFlag: sides in the trim's
                                * colour */
  int            section;      /* renderCommandQueueOffset / 32 */
  int            current;      /* currentSegmentQueueOffset / 32 */
  int            barrier;      /* barrierSegmentQueueOffset / 32 */
  int            ring_start;   /* first place in use */
  int            ring_end;     /* place after the last */
  int            bottom_count;
  u32            ring[RING_SIZE];    /* edgeSortBuffer */
  bottom_t       bottoms[RING_SIZE]; /* renderDataBuffer */
  waiting_part_t waiting[RING_SIZE];
} paint_state_t;

/**
 * The state of a game.
 */
struct scrstate
{
  STATE(STATE_FIELD)
  random_state_t random;           /* offset 0x53ea2 */
  int            infinite_boost;   /* set by the front end */
  u32           *screen[2];        /* set by the host: two pictures, or one
                                    * twice */
  u8             lap_records[RECORDS_SIZE];  /* lapRecordTable */
  u8             race_records[RECORDS_SIZE]; /* raceRecordTable */
  season_t       season;           /* as it was at its start */
  menu_t         menu;

  int            square_x;         /* the segment's square, relative to the */
  int            square_z;         /* car's */

  /* What Scene.c finds for Paint.c to draw */
  int            section_count;    /* renderCommandQueueOffset / 32 */
  int            far_section;      /* farSegmentQueueOffset / 32 */
  int            opponent_section; /* opponentSegmentQueueOffset / 32, or -1 */
  int            line_end;         /* words used in line_buffer */
  int            far_end;          /* words used in far_points */

  scene_state_t  scene;
  paint_state_t  paint;

  u32            opponent_lines[OPPONENT_LINES];
  road_section_t sections[MAX_SECTIONS];
  s16            line_buffer[LINE_WORDS + LINE_MARGIN];

  /* The road in the distance, made by build_far_points() */
  s16            far_points[FAR_WORDS];      /* segmentGeometryData */
  int            far_start[MAX_SEGMENTS];    /* segmentDataPointers, as places
                                              * in far_points */
  u8             render_depth[MAX_SEGMENTS]; /* segmentRenderDepthTable */

  u8             drawbridge[DRAWBRIDGE_BYTES + DRAWBRIDGE_MARGIN];
};

/* ----------------------------------------------------------------------- */

extern const u8 *game_data; /* the original program's data */

#define W(x)           ((s16) (x))
#define HIGH(x)        ((x) >> 8 & 0xff)
#define LOW(x)         ((x) & 0xff)
#define NEGATIVE(byte) ((byte) & 0x80)

/* Axes */
enum
{
  X,
  Y,
  Z
};

/**
 * Take the sign off a value.
 *
 * \param[in] v Value, 16 bits.
 *
 * \return Size of the value. That of -$8000 is itself.
 */
static inline int absolute(int v)
{
  return v < 0 ? W(-v) : v;
}

/**
 * Multiply 1.15 fixed point values.
 *
 * \param[in] a First value.
 * \param[in] b Second value.
 *
 * \return Product.
 */
static inline int scale(int a, int b)
{
  return W(a * b >> 15);
}

#endif /* STUNTCARRACER_STATE_H */
