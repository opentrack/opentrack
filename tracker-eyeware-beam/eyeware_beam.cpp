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

eyeware_beam_tracker::eyeware_beam_tracker()
{
}

eyeware_beam_tracker::~eyeware_beam_tracker()
{
    QMutexLocker lck(&mtx);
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

void eyeware_beam_tracker::data(double *data)
{
    QMutexLocker lck(&mtx);

    // Non-blocking poll: only read a new state set when Beam has delivered one.
    if (api && api->wait_for_new_tracking_state_set(last_update_timestamp, 0))
    {
        const auto state_set = api->get_latest_tracking_state_set();
        const auto& head_pose = state_set.user_state().head_pose;
        if (head_pose.confidence != EW_BET_LOST_TRACKING)
        {
            extract_translation(head_pose.translation_from_hcs_to_wcs, last_translation_x_cm,
                                last_translation_y_cm, last_translation_z_cm);
            extract_rotation_angles(head_pose.rotation_from_hcs_to_wcs, last_pitch_deg,
                                    last_roll_deg, last_yaw_deg);
        }
    }

    data[TX] = last_translation_x_cm;
    data[TY] = last_translation_y_cm;
    data[TZ] = last_translation_z_cm;
    data[Yaw] = last_yaw_deg;
    data[Pitch] = last_pitch_deg;
    data[Roll] = last_roll_deg;
}

eyeware_beam_dialog::eyeware_beam_dialog()
{
    ui.setupUi(this);

    connect(ui.buttonBox, SIGNAL(accepted()), this, SLOT(doOK()));
}

void eyeware_beam_dialog::doOK()
{
    close();
}

OPENTRACK_DECLARE_TRACKER(eyeware_beam_tracker, eyeware_beam_dialog, eyeware_beam_metadata)
