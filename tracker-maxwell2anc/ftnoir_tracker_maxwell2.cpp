/* Copyright (c) 2026, Hitashl
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */

#include "ftnoir_tracker_maxwell2.h"
#include "maxwell_hid.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include <QMutexLocker>

using namespace std::chrono_literals;

namespace
{

// The stream runs at about 60 Hz even with the head still.
constexpr auto listen_first = 300ms; // after opening the device: is the stream already on?
constexpr auto quiet_limit = 1000ms; // while tracking, no data for this long: ask for the stream again
constexpr auto retry_fast = 1000ms;
constexpr auto retry_slow = 3000ms;
constexpr int fast_retries = 5;
constexpr auto frame_lost = 5000ms; // after a gap this long the headset may have restarted

// Calibration. The dialog's texts quote these durations.
constexpr auto front_time = 4s; // looking straight ahead, before and after each gesture
constexpr auto gesture_time = 12s;
constexpr double min_purity = .9;
constexpr double min_amplitude = 5;  // degrees
constexpr double max_turn_tilt = 25; // degrees between a head turn's axis and the vertical
constexpr double max_mismatch = 25;  // degrees between the nod's and the tilt's "left"

// A stored axis, or `fallback` if the settings hold something that is not a direction.
maxwell::vec3 axis_or(const maxwell::vec3& v, const maxwell::vec3& fallback)
{
    const double norm = std::sqrt(maxwell::dot(v, v));
    return norm > .5 && norm < 1.5 ? maxwell::normalized(v) : fallback;
}

bool is_gesture(maxwell2_calibration phase)
{
    return phase == maxwell2_calibration::nod || phase == maxwell2_calibration::turn || phase == maxwell2_calibration::tilt;
}

bool is_running(maxwell2_calibration phase)
{
    return phase == maxwell2_calibration::front || is_gesture(phase);
}

} // namespace

maxwell2_tracker::maxwell2_tracker()
{
    const maxwell2_settings s;
    mount_left = axis_or({ *s.left_x, *s.left_y, *s.left_z }, maxwell::default_mount_left);
    mount_up = axis_or({ *s.up_x, *s.up_y, *s.up_z }, maxwell::default_mount_up);
}

maxwell2_tracker::~maxwell2_tracker()
{
    requestInterruption();
    wait();
}

module_status maxwell2_tracker::start_tracker(QFrame*)
{
    start();
    return status_ok();
}

void maxwell2_tracker::set_status(maxwell2_state state, bool dongle, double hz)
{
    QMutexLocker l(&mtx);
    st.state = state;
    st.dongle = dongle;
    st.hz = hz;
    if (state != maxwell2_state::tracking)
        have_sample = false;
}

maxwell2_status maxwell2_tracker::status()
{
    QMutexLocker l(&mtx);
    maxwell2_status ret = st;
    if (is_running(ret.calibration))
        ret.seconds_left = std::max(0., std::chrono::duration<double>(phase_end - steady::now()).count());
    return ret;
}

void maxwell2_tracker::start_calibration(bool full_)
{
    requested = full_ ? request::full : request::quick;
}

void maxwell2_tracker::cancel_calibration()
{
    requested = request::cancel;
}

// Runs on the tracker thread for every orientation sample.
//
// A calibration is: look ahead, gesture, look ahead, [gesture, look ahead, ...]. Each
// gesture starts from the pose held at the end of the "look ahead" before it. The last
// "look ahead" ends by making that pose the centre.
void maxwell2_tracker::calibrate(const maxwell::quat& sample)
{
    switch (const request r = requested.exchange(request::none))
    {
    case request::none:
        break;
    case request::quick:
    case request::full:
        full = r == request::full;
        step = 0;
        begin_front(maxwell2_calibration::nod);
        break;
    case request::cancel:
        if (is_running(phase)) // it may have ended by itself in the meantime
        {
            phase = maxwell2_calibration::idle;
            QMutexLocker l(&mtx);
            st.calibration = phase;
        }
        break;
    }

    if (phase == maxwell2_calibration::front)
    {
        if (steady::now() < phase_end)
            return;
        if (next == maxwell2_calibration::done)
        {
            finish_calibration(sample);
            return;
        }

        move.begin(sample, next != maxwell2_calibration::turn);
        phase = next;
        step++;
        maxwell::beep(880, 150);

        QMutexLocker l(&mtx);
        phase_end = steady::now() + gesture_time;
        st.calibration = phase;
        st.step = step;
    }
    else if (is_gesture(phase))
    {
        move.add(sample);
        if (steady::now() >= phase_end)
            end_gesture();
    }
}

void maxwell2_tracker::begin_front(maxwell2_calibration then)
{
    phase = maxwell2_calibration::front;
    next = then;

    QMutexLocker l(&mtx);
    phase_end = steady::now() + front_time;
    st.calibration = phase;
    st.next = then;
    st.step = step;
    st.steps = full ? 3 : 1;
    st.failure = maxwell2_failure::none;
}

void maxwell2_tracker::end_gesture()
{
    maxwell::vec3 axis;
    double purity = 0;

    if (!move.solve(axis, purity) || move.amplitude() < min_amplitude)
        return fail_calibration(maxwell2_failure::too_small);
    if (purity < min_purity)
        return fail_calibration(maxwell2_failure::not_clean);

    maxwell2_calibration then = maxwell2_calibration::done;

    switch (phase)
    {
    case maxwell2_calibration::nod:
        nod_axis = axis;
        tilt_up = move.up();
        if (full)
            then = maxwell2_calibration::turn;
        break;
    case maxwell2_calibration::turn:
        // Gravity already says which way is up, so it does not matter which side came first.
        if (maxwell::dot(axis, move.up()) < 0)
            axis = { -axis.x, -axis.y, -axis.z };
        if (maxwell::angle_deg(axis, move.up()) > max_turn_tilt)
            return fail_calibration(maxwell2_failure::wrong_gesture);
        turn_axis = axis;
        then = maxwell2_calibration::tilt;
        break;
    case maxwell2_calibration::tilt:
        tilt_axis = axis;
        tilt_up = move.up();
        break;
    default:
        return;
    }

    maxwell::beep(880, 120);
    maxwell::beep(880, 120);
    begin_front(then);
}

void maxwell2_tracker::finish_calibration(const maxwell::quat& sample)
{
    maxwell::vec3 left;
    double mismatch = 0;

    if (full)
    {
        left = maxwell::left_from_gestures(nod_axis, tilt_axis, tilt_up, mismatch);
        if (mismatch > max_mismatch)
            return fail_calibration(maxwell2_failure::mismatch);
    }
    else
        // The nod started upward, which is a rotation about minus left.
        left = maxwell::normalized(maxwell::reject({ -nod_axis.x, -nod_axis.y, -nod_axis.z }, tilt_up));

    {
        QMutexLocker l(&mtx);

        st.correction = maxwell::angle_deg(left, maxwell::normalized(maxwell::reject(mount_left, tilt_up)));
        st.mismatch = mismatch;

        mount_left = left;
        if (full)
            mount_up = turn_axis;
        set_zero(sample); // the wearer is looking straight ahead: centre here

        st.left = mount_left;
        st.up = mount_up;
        st.has_up = full;
        st.result_id++;

        phase = maxwell2_calibration::done;
        st.calibration = phase;
    }

    maxwell::beep(880, 120);
    maxwell::beep(1100, 120);
    maxwell::beep(1320, 250);
}

void maxwell2_tracker::fail_calibration(maxwell2_failure why)
{
    {
        QMutexLocker l(&mtx);
        st.failure = why;
        st.failed_gesture = phase;
        phase = maxwell2_calibration::failed;
        st.calibration = phase;
    }
    maxwell::beep(330, 400);
}

void maxwell2_tracker::run()
{
    maxwell::device dev;
    std::vector<maxwell::candidate> candidates;
    unsigned next_candidate = 0;

    // Whether we switched the stream on, and whether it was already running before that. If it
    // was, it is left running, even if it had to be switched on again. Losing the device resets
    // neither: the dongle leaves the bus while the headset restarts, and may come back with our
    // stream already running.
    bool we_enabled = false, found_running = false;
    int retries = 0;
    steady::time_point opened, last_data, last_enable, rate_start;
    steady::time_point last_sample; // like last_data, but opening a device does not touch it
    unsigned rate_count = 0;
    double hz = 0;

    const auto abort_calibration = [&]
    {
        if (is_running(phase))
            fail_calibration(maxwell2_failure::no_data);
    };

    const auto release = [&](bool device_present)
    {
        if (device_present && we_enabled && !found_running)
        {
            (void)dev.set_tracking(false);
            if (last_sample == steady::time_point{}) // no answer here: the other interface may be in use already
                we_enabled = false;
        }
        dev.close();
        abort_calibration();
        set_status(maxwell2_state::searching, false, 0);
    };

    while (!isInterruptionRequested())
    {
        if (!dev.is_open())
        {
            if (next_candidate >= candidates.size())
            {
                candidates = maxwell::enumerate();
                next_candidate = 0;
            }
            if (candidates.empty() || !dev.open(candidates[next_candidate++]))
            {
                for (int i = 0; i < 4 && !isInterruptionRequested(); i++)
                    msleep(250);
                continue;
            }
            retries = 0;
            hz = 0;
            rate_count = 0;
            opened = last_data = last_enable = rate_start = steady::now();
            set_status(maxwell2_state::waiting, dev.is_dongle(), 0);
        }

        float f[4];
        const maxwell::read_result r = dev.read(f, 100);
        const auto now = steady::now();

        if (r == maxwell::read_result::error)
        {
            release(false); // unplugged: nothing to write to
            msleep(10);     // in case it opens again and fails the same way
            continue;
        }

        if (r == maxwell::read_result::quat)
        {
            const maxwell::quat sample = maxwell::from_wire(f);
            const bool resumed = now - last_sample > frame_lost;

            // Not just the last reports of a stream that is being switched off.
            if (!we_enabled && now - opened > listen_first)
                found_running = true;

            rate_count++;
            if (now - rate_start >= 1s)
            {
                hz = rate_count / std::chrono::duration<double>(now - rate_start).count();
                rate_count = 0;
                rate_start = now;
            }

            {
                QMutexLocker l(&mtx);
                q = sample;
                // The headset's heading reference does not survive a restart.
                if (!have_zero || resumed)
                    set_zero(sample);
                have_sample = true;
                st.state = maxwell2_state::tracking;
                st.dongle = dev.is_dongle();
                st.hz = hz;
            }

            // The calibration's beeps block for a moment; count the silence from after them.
            calibrate(sample);
            last_data = last_sample = steady::now();
            retries = 0;
            continue;
        }

        // Only this thread writes the state, so it can be read without the lock.
        const auto quiet = now - last_data;
        if (quiet < (st.state == maxwell2_state::tracking ? quiet_limit : listen_first))
            continue;

        abort_calibration();
        set_status(maxwell2_state::waiting, dev.is_dongle(), 0);

        if (retries > 0 && now - last_enable < (retries < fast_retries ? retry_fast : retry_slow))
            continue;

        // Headset on the cable while it is paired to the dongle (or the reverse): try the other one.
        // It may have been plugged in only now, so look again.
        if (retries >= 3 && maxwell::enumerate().size() > 1)
        {
            release(true);
            continue;
        }

        (void)dev.set_tracking(true);
        we_enabled = true;
        last_enable = now;
        retries++;
    }

    if (dev.is_open())
        release(true);
}

void maxwell2_tracker::data(double* data)
{
    QMutexLocker l(&mtx);

    // Without fresh data (headset off, dongle unplugged) the last pose is held.
    if (have_sample && have_zero)
        last = maxwell::to_opentrack(maxwell::relative_head(zero, q, frame));

    data[TX] = 0;
    data[TY] = 0;
    data[TZ] = 0;
    data[Yaw] = last.yaw;
    data[Pitch] = last.pitch;
    data[Roll] = last.roll;
}

// The headset reports an absolute orientation whose heading is arbitrary, so the
// current pose becomes the reference here and opentrack uses identity as its centre.
bool maxwell2_tracker::center()
{
    QMutexLocker l(&mtx);

    if (have_sample)
        set_zero(q);
    return true;
}

void maxwell2_tracker::set_zero(const maxwell::quat& pose)
{
    zero = pose;
    frame = maxwell::frame_at(pose, mount_left, mount_up);
    have_zero = true;
}

OPENTRACK_DECLARE_TRACKER(maxwell2_tracker, maxwell2_dialog, maxwell2_metadata)
