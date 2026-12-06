/* Copyright (c) 2023 Eyeware Tech SA https://www.eyeware.tech
 * Copyright (c) 2026, Troy Telford
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */

#include "eyeware_beam.h"

#include <QMutexLocker>

#include <cmath>
#include <exception>

static constexpr double rad_to_deg = 180.0 / M_PI;
static constexpr double m_to_cm = 100.0;
static constexpr double epsilon = 0.000001;
// How long to "hold" Beam's recenter, like a hotkey; a short hold also lets
// Beam recalibrate eye tracking.
static constexpr double recenter_hold_ms = 500.0;

using namespace eyeware::beam_eye_tracker;

eyeware_beam_tracker::eyeware_beam_tracker()
{
}

eyeware_beam_tracker::~eyeware_beam_tracker()
{
    QMutexLocker lck(&mtx);
    if (api && recentering)
        api->recenter_sim_game_camera_end();
    api.reset();
}

module_status eyeware_beam_tracker::start_tracker(QFrame*)
{
    QMutexLocker lck(&mtx);
    try
    {
        api = std::make_unique<eyeware::beam_eye_tracker::API>(
            "opentrack", eyeware::beam_eye_tracker::ViewportGeometry());
        // Launches the Beam app and starts tracking if it isn't running yet.
        api->attempt_starting_the_beam_eye_tracker();
    }
    catch (const std::exception& e)
    {
        return error(QString("Eyeware Beam initialization has failed: %1").arg(e.what()));
    }
    catch (...)
    {
        return error("Eyeware Beam initialization has failed");
    }

    return status_ok();
}

void eyeware_beam_tracker::extract_translation(const eyeware::beam_eye_tracker::Vector3D& t,
                                               double& translation_x_cm,
                                               double& translation_y_cm,
                                               double& translation_z_cm)
{
    translation_x_cm = +t.x * m_to_cm;
    translation_y_cm = -t.y * m_to_cm;
    translation_z_cm = +t.z * m_to_cm;
}

void eyeware_beam_tracker::extract_rotation_angles(const eyeware::beam_eye_tracker::Matrix3x3& R,
                                                   double& pitch_deg,
                                                   double& roll_deg,
                                                   double& yaw_deg)
{
    double r00 = static_cast<double>(R[0][0]);
    double r10 = static_cast<double>(R[1][0]);
    double r11 = static_cast<double>(R[1][1]);
    double r12 = static_cast<double>(R[1][2]);
    double r20 = static_cast<double>(R[2][0]);
    double r21 = static_cast<double>(R[2][1]);
    double r22 = static_cast<double>(R[2][2]);

    double dy = std::sqrt(r00 * r00 + r10 * r10);
    yaw_deg = -std::atan2(-r20, dy) * rad_to_deg;
    roll_deg = 0.0;
    if (dy > epsilon)
    {
        pitch_deg = -std::atan2(r21, r22) * rad_to_deg;
        roll_deg = +std::atan2(r10, r00) * rad_to_deg;
    }
    else
    {
        pitch_deg = -std::atan2(-r12, r11) * rad_to_deg;
    }
}

void eyeware_beam_tracker::update_from_game_camera()
{
    // Beam's smoothed camera pose, sampled at opentrack's rate rather than the
    // webcam's. It is already filtered and mapped by the Beam app, and combines
    // head and eye tracking with the weights below (1.0 = as configured in Beam).
    const SimGameCameraState state = api->sample_smooth_sim_game_camera_state();
    if (state.timestamp_in_seconds == NULL_DATA_TIMESTAMP)
        return;

    const SimCameraTransform3D t = api->compute_smooth_sim_game_camera_transform_parameters(
        state, float(s.eye_weight), float(s.head_weight));

    // Beam uses the FreeTrack angle convention (x left, y up, z forward;
    // intrinsic roll-yaw-pitch). opentrack's yaw and pitch have the opposite
    // sign of FreeTrack's, see proto-ft.
    last_yaw_deg = -t.yaw_in_radians * rad_to_deg;
    last_pitch_deg = -t.pitch_in_radians * rad_to_deg;
    last_roll_deg = +t.roll_in_radians * rad_to_deg;
    last_translation_x_cm = +t.x_in_meters * m_to_cm;
    last_translation_y_cm = +t.y_in_meters * m_to_cm;
    last_translation_z_cm = +t.z_in_meters * m_to_cm;
}

void eyeware_beam_tracker::update_from_head_pose()
{
    // Non-blocking poll: only read a new state set when Beam has delivered one.
    if (!api->wait_for_new_tracking_state_set(last_update_timestamp, 0))
        return;

    const auto state_set = api->get_latest_tracking_state_set();
    const auto& head_pose = state_set.user_state().head_pose;
    if (head_pose.confidence == EW_BET_LOST_TRACKING)
        return;

    extract_translation(head_pose.translation_from_hcs_to_wcs, last_translation_x_cm,
                        last_translation_y_cm, last_translation_z_cm);
    extract_rotation_angles(head_pose.rotation_from_hcs_to_wcs, last_pitch_deg,
                            last_roll_deg, last_yaw_deg);
}

void eyeware_beam_tracker::data(double *data)
{
    QMutexLocker lck(&mtx);

    if (api)
    {
        if (recentering && recenter_timer.elapsed_ms() >= recenter_hold_ms)
        {
            api->recenter_sim_game_camera_end();
            recentering = false;
        }

        if (s.source == beam_source_game_camera)
            update_from_game_camera();
        else
            update_from_head_pose();
    }

    data[TX] = last_translation_x_cm;
    data[TY] = last_translation_y_cm;
    data[TZ] = last_translation_z_cm;
    data[Yaw] = last_yaw_deg;
    data[Pitch] = last_pitch_deg;
    data[Roll] = last_roll_deg;
}

bool eyeware_beam_tracker::center()
{
    QMutexLocker lck(&mtx);

    // The raw head pose is centered by opentrack as usual.
    if (s.source != beam_source_game_camera || !api)
        return false;

    // Let Beam recenter its camera instead, so opentrack doesn't stack its own
    // offset on top. Returning true tells opentrack to use identity as center.
    if (!recentering)
    {
        if (!api->recenter_sim_game_camera_start())
            return false;
        recentering = true;
    }
    recenter_timer.start();
    return true;
}

eyeware_beam_dialog::eyeware_beam_dialog()
{
    ui.setupUi(this);

    ui.source->addItem(tr("Beam game camera (recommended)"), int(beam_source_game_camera));
    ui.source->addItem(tr("Raw head pose"), int(beam_source_head_pose));

    tie_setting(s.source, ui.source);
    tie_setting(s.head_weight, ui.head_weight);
    tie_setting(s.eye_weight, ui.eye_weight);

    connect(ui.source, &QComboBox::currentIndexChanged, this, [this](int) { update_controls(); });
    update_controls();

    connect(ui.buttonBox, &QDialogButtonBox::accepted, this, &eyeware_beam_dialog::doOK);
    connect(ui.buttonBox, &QDialogButtonBox::rejected, this, &eyeware_beam_dialog::doCancel);
}

void eyeware_beam_dialog::update_controls()
{
    const bool game_camera = s.source == beam_source_game_camera;
    ui.head_weight->setEnabled(game_camera);
    ui.eye_weight->setEnabled(game_camera);
    ui.game_camera_note->setVisible(game_camera);
}

void eyeware_beam_dialog::doOK()
{
    s.b->save();
    close();
}

void eyeware_beam_dialog::doCancel()
{
    s.b->reload();
    close();
}

OPENTRACK_DECLARE_TRACKER(eyeware_beam_tracker, eyeware_beam_dialog, eyeware_beam_metadata)
