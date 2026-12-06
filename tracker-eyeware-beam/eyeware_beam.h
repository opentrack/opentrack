/* Copyright (c) 2023 Eyeware Tech SA https://www.eyeware.tech
 * Copyright (c) 2026, Troy Telford
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */

#pragma once

#include "api/plugin-api.hpp"
#include "compat/timer.hpp"
#include "options/options.hpp"

#include "ui_eyeware_beam.h"

#include "eyeware/beam_eye_tracker.h"

#include <QObject>
#include <QMutex>

#include <memory>

enum eyeware_beam_source : int
{
    // Beam's smoothed in-game camera pose, combining head and eye tracking
    // as configured in the Beam app. Recommended by Eyeware.
    beam_source_game_camera = 0,
    // Raw head pose only, for use with opentrack's own filters and curves.
    beam_source_head_pose = 1,
};

struct eyeware_beam_settings : options::opts
{
    options::value<eyeware_beam_source> source;
    options::value<double> head_weight;
    options::value<double> eye_weight;

    eyeware_beam_settings() :
        opts("eyeware-beam"),
        source(b, "signal-source", beam_source_game_camera),
        head_weight(b, "head-weight", 1.0),
        eye_weight(b, "eye-weight", 1.0)
    {}
};

class eyeware_beam_tracker : public QObject, public ITracker
{
    Q_OBJECT

public:
    eyeware_beam_tracker();
    ~eyeware_beam_tracker() override;
    module_status start_tracker(QFrame* frame) override;
    void data(double *data) override;
    bool center() override;

private:
    void update_from_game_camera();
    void update_from_head_pose();

    static void extract_translation(const eyeware::beam_eye_tracker::Vector3D& t,
                                    double& translation_x_cm,
                                    double& translation_y_cm,
                                    double& translation_z_cm);
    static void extract_rotation_angles(const eyeware::beam_eye_tracker::Matrix3x3& R,
                                        double& pitch_deg, double& roll_deg, double& yaw_deg);

    eyeware_beam_settings s;

    std::unique_ptr<eyeware::beam_eye_tracker::API> api;
    eyeware::beam_eye_tracker::Timestamp last_update_timestamp = eyeware::beam_eye_tracker::NULL_DATA_TIMESTAMP;

    // Beam's recentering is a start/end pair, like a hotkey press and release.
    bool recentering = false;
    Timer recenter_timer;

    QMutex mtx;

    double last_pitch_deg = 0.0;
    double last_roll_deg = 0.0;
    double last_yaw_deg = 0.0;
    double last_translation_x_cm = 0.0;
    double last_translation_y_cm = 0.0;
    double last_translation_z_cm = 0.0;
};

class eyeware_beam_dialog : public ITrackerDialog
{
    Q_OBJECT

public:
    eyeware_beam_dialog();
    void register_tracker(ITracker * x) override { tracker = static_cast<eyeware_beam_tracker*>(x); }
    void unregister_tracker() override { tracker = nullptr; }

private:
    void update_controls();

    Ui::eyeware_beam_ui ui;
    eyeware_beam_settings s;
    eyeware_beam_tracker* tracker = nullptr;

private Q_SLOTS:
    void doOK();
    void doCancel();
};

class eyeware_beam_metadata : public Metadata
{
    Q_OBJECT
    QString name() override { return QString("Eyeware Beam"); }
    QIcon icon() override { return QIcon(":/images/eyeware_beam_logo.png"); }
};
