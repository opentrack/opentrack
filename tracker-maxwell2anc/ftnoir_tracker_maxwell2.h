/* Copyright (c) 2026, Hitashl
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */

// opentrack tracker for the head tracker built into the Audeze Maxwell 2 ANC.
// Rotation only (yaw, pitch, roll); the headset has no position tracking.

#pragma once

#include "api/plugin-api.hpp"
#include "maxwell2_texts.hpp"
#include "options/options.hpp"
#include "orientation.hpp"

#include <atomic>
#include <chrono>

#include <QDeadlineTimer>
#include <QGroupBox>
#include <QLabel>
#include <QMutex>
#include <QPushButton>
#include <QThread>
#include <QTimer>

struct maxwell2_settings : options::opts
{
    // The head's left and up axes in sensor coordinates, as found by the calibration.
    value<double> left_x, left_y, left_z, up_x, up_y, up_z;

    maxwell2_settings()
        : opts("tracker-maxwell2anc"),
          left_x(b, "mount-left-x", maxwell::default_mount_left.x),
          left_y(b, "mount-left-y", maxwell::default_mount_left.y),
          left_z(b, "mount-left-z", maxwell::default_mount_left.z),
          up_x(b, "mount-up-x", maxwell::default_mount_up.x),
          up_y(b, "mount-up-y", maxwell::default_mount_up.y),
          up_z(b, "mount-up-z", maxwell::default_mount_up.z)
    {
    }
};

enum class maxwell2_state
{
    searching, // no headset or dongle found
    waiting,   // device open, no orientation data (headset off or out of range)
    tracking,
};

enum class maxwell2_calibration
{
    idle,
    front, // wearer looks straight ahead, still
    nod,   // up and down
    turn,  // left and right
    tilt,  // toward one shoulder, then the other
    done,
    failed,
};

enum class maxwell2_failure
{
    none,
    too_small,     // hardly any movement
    not_clean,     // the movement was not about a single axis
    wrong_gesture, // a turn that was not about the vertical
    mismatch,      // nod and tilt disagree about where "left" is
    no_data,       // the headset stopped sending
};

struct maxwell2_status
{
    maxwell2_state state = maxwell2_state::searching;
    bool dongle = false;
    double hz = 0;

    maxwell2_calibration calibration = maxwell2_calibration::idle;
    maxwell2_calibration next = maxwell2_calibration::idle; // during `front`: what follows
    int step = 0, steps = 0;                                // which gesture, out of how many
    double seconds_left = 0;                                // of the current phase

    unsigned result_id = 0; // goes up with every successful calibration
    maxwell::vec3 left, up; // what it found
    bool has_up = false;    // false after a quick calibration, which measures only `left`
    double correction = 0;  // how far `left` moved, degrees
    double mismatch = 0;    // angle between the nod's and the tilt's idea of `left`, degrees

    maxwell2_failure failure = maxwell2_failure::none;
    maxwell2_calibration failed_gesture = maxwell2_calibration::idle;
};

class maxwell2_tracker : public ITracker, private QThread
{
public:
    maxwell2_tracker();
    ~maxwell2_tracker() override;
    module_status start_tracker(QFrame*) override;
    void data(double* data) override;
    bool center() override;

    maxwell2_status status();
    // full: nod, turn and tilt. Otherwise only the nod.
    void start_calibration(bool full);
    // Back to idle, keeping the calibration in use. Does nothing if none is running.
    void cancel_calibration();

protected:
    void run() override;

private:
    using steady = std::chrono::steady_clock;

    void set_status(maxwell2_state state, bool dongle, double hz);
    void set_zero(const maxwell::quat& pose); // call with mtx held

    void calibrate(const maxwell::quat& sample);
    void begin_front(maxwell2_calibration then);
    void end_gesture();
    void finish_calibration(const maxwell::quat& sample);
    void fail_calibration(maxwell2_failure why);

    QMutex mtx;
    maxwell::quat q, zero;              // sensor to world; guarded by mtx
    maxwell::vec3 mount_left, mount_up; // guarded by mtx
    maxwell::head_frame frame;          // head axes at the zero pose; guarded by mtx
    bool have_sample = false, have_zero = false;
    maxwell::angles last;         // last pose handed to opentrack
    maxwell2_status st;           // guarded by mtx
    steady::time_point phase_end; // guarded by mtx

    // Calibration state, owned by the tracker thread.
    enum class request
    {
        none,
        quick,
        full,
        cancel,
    };
    std::atomic<request> requested{ request::none }; // written by the dialog
    bool full = false;
    maxwell2_calibration phase = maxwell2_calibration::idle, next = maxwell2_calibration::idle;
    int step = 0;
    maxwell::gesture move;
    maxwell::vec3 nod_axis, turn_axis, tilt_axis, tilt_up;
};

class maxwell2_dialog : public ITrackerDialog
{
    Q_OBJECT
public:
    maxwell2_dialog();
    void register_tracker(ITracker* t) override;
    void unregister_tracker() override;

private:
    using text = const char* maxwell2_texts::*;

    QString t(text which) const;
    void retranslate(); // every fixed text
    void refresh();     // status, calibration buttons and instructions, several times a second
    void fit();
    void calibration_clicked(bool full);
    QString instructions(const QString& caption, const QString& headline, const QString& detail, const QString& count, const QString& color) const;

    maxwell2_settings s;
    maxwell2_tracker* tracker = nullptr;

    QLabel* status_label = nullptr;
    QGroupBox* about_box = nullptr;
    QLabel* center_label = nullptr;
    QLabel* warning_label = nullptr;
    QLabel* saved_label = nullptr;
    QGroupBox* calibration_box = nullptr;
    QLabel* full_label = nullptr;
    QLabel* quick_label = nullptr;
    QPushButton* full_button = nullptr;
    QPushButton* quick_button = nullptr;
    QLabel* hint_label = nullptr;
    QLabel* calibration_label = nullptr;
    QPushButton* close_button = nullptr;

    QString dim, good, bad; // colours that read well on the window's background
    QTimer timer;
    unsigned saved_result = 0;
    bool can_cancel = false;     // a calibration is running and its button says "Cancel"
    QDeadlineTimer just_changed; // until it expires, clicks on those buttons are ignored
};

class maxwell2_metadata : public Metadata
{
    Q_OBJECT

    QString name() override { return tr("Audeze Maxwell 2 ANC"); }
    QIcon icon() override { return QIcon(":/images/opentrack.png"); }
};
