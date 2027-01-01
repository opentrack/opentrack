/* Copyright (c) 2026, Hitashl
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */

// Every text of the tracker's window, in English.
//
// The dialog passes them through QCoreApplication::translate() with the context
// "maxwell2_dialog", so they are translated with opentrack's own language setting and
// lang/*.ts files. QT_TRANSLATE_NOOP only marks them for lupdate.
//
// Texts are UTF-8. `%1`, `%2`, `%3` are filled in by the dialog and must stay;
// <b>...</b> is bold.

#pragma once

#include <QtGlobal>

struct maxwell2_texts
{
    const char* close;

    // Connection status. %1 is `link_dongle` or `link_cable`, %2 the data rate.
    const char* status_stopped;
    const char* status_searching;
    const char* status_waiting;
    const char* status_tracking;
    const char* link_dongle;
    const char* link_cable;

    const char* about_title;
    const char* center_note;
    const char* warning;
    const char* saved_note;

    const char* calibration_title;
    const char* full_about;  // shown above `full_button`
    const char* quick_about; // shown above `quick_button`
    const char* full_button;
    const char* quick_button;
    const char* cancel_button; // replaces the running calibration's button text
    const char* follow_hint;

    // The instruction box while no calibration is running.
    const char* idle_stopped;
    const char* idle_no_headset;
    const char* idle_ready;

    // "Look straight ahead" phases: a headline and what comes next.
    const char* front_headline;
    const char* front_then_nod;
    const char* front_then_turn;
    const char* front_then_tilt;
    const char* front_then_done;

    // Gestures. `step`: %1 of %2, %3 is the gesture's name.
    const char* step;
    const char* nod_name;
    const char* turn_name;
    const char* tilt_name;
    const char* nod_headline;
    const char* nod_detail;
    const char* turn_headline;
    const char* turn_detail;
    const char* tilt_headline;
    const char* tilt_detail;

    // Results. %1 is an angle in degrees, or a gesture's name in the failures.
    const char* done_headline;
    const char* done_correction;
    const char* done_mismatch;
    const char* failed_headline;
    const char* fail_too_small;
    const char* fail_not_clean;
    const char* fail_wrong_gesture;
    const char* fail_mismatch;
    const char* fail_no_data;
};

inline constexpr maxwell2_texts maxwell2_english = {
    .close = QT_TRANSLATE_NOOP("maxwell2_dialog", "Close"),

    .status_stopped = QT_TRANSLATE_NOOP("maxwell2_dialog", "Tracking is stopped. Press Start in opentrack."),
    .status_searching = QT_TRANSLATE_NOOP("maxwell2_dialog", "Looking for the headset or its dongle..."),
    .status_waiting = QT_TRANSLATE_NOOP("maxwell2_dialog", "Connected (%1), but no data. Is the headset on?"),
    .status_tracking = QT_TRANSLATE_NOOP("maxwell2_dialog", "Working (%1), %2 Hz"),
    .link_dongle = QT_TRANSLATE_NOOP("maxwell2_dialog", "wireless dongle"),
    .link_cable = QT_TRANSLATE_NOOP("maxwell2_dialog", "USB cable"),

    .about_title = QT_TRANSLATE_NOOP("maxwell2_dialog", "Important"),
    .center_note = QT_TRANSLATE_NOOP("maxwell2_dialog",
                                     "Tracks head rotation only (yaw, pitch, roll). The forward direction drifts slowly: bind a key "
                                     "to Center in Options and press it while looking straight ahead with your head level."),
    .warning = QT_TRANSLATE_NOOP("maxwell2_dialog",
                                 "<b>Warning:</b> always power the headset on while you are wearing it. The sensor takes its "
                                 "reference from the position the headset is in at the moment it powers on. If you power it on "
                                 "lying on a desk or hanging on a stand, looking up or down will also tilt the view and you "
                                 "will have to calibrate again."),
    .saved_note = QT_TRANSLATE_NOOP("maxwell2_dialog",
                                    "<b>Note:</b> the calibration is saved. If you always power the headset on while wearing it, "
                                    "you do not need to repeat it."),

    .calibration_title = QT_TRANSLATE_NOOP("maxwell2_dialog", "Calibration"),
    .full_about = QT_TRANSLATE_NOOP("maxwell2_dialog",
                                    "Measures all three head movements: up and down, left and right, and tilt. "
                                    "It is the most accurate. Takes 52 seconds."),
    .quick_about = QT_TRANSLATE_NOOP("maxwell2_dialog", "Measures up and down only. Good for a quick touch-up. Takes 20 seconds."),
    .full_button = QT_TRANSLATE_NOOP("maxwell2_dialog", "Full calibration"),
    .quick_button = QT_TRANSLATE_NOOP("maxwell2_dialog", "Quick calibration"),
    .cancel_button = QT_TRANSLATE_NOOP("maxwell2_dialog", "Cancel"),
    .follow_hint = QT_TRANSLATE_NOOP("maxwell2_dialog", "Follow the instructions in the box below and the beeps, in the order shown."),

    .idle_stopped = QT_TRANSLATE_NOOP("maxwell2_dialog", "Press Start in opentrack to be able to calibrate."),
    .idle_no_headset = QT_TRANSLATE_NOOP("maxwell2_dialog", "Waiting for the headset to be able to calibrate."),
    .idle_ready = QT_TRANSLATE_NOOP("maxwell2_dialog", "Choose a calibration to begin."),

    .front_headline = QT_TRANSLATE_NOOP("maxwell2_dialog", "Look straight ahead and hold still"),
    .front_then_nod = QT_TRANSLATE_NOOP("maxwell2_dialog", "At the beep: look UP, then down, slowly."),
    .front_then_turn = QT_TRANSLATE_NOOP("maxwell2_dialog", "At the beep: turn your head LEFT, then right."),
    .front_then_tilt = QT_TRANSLATE_NOOP("maxwell2_dialog", "At the beep: tilt your head toward your RIGHT shoulder, then toward the left one."),
    .front_then_done = QT_TRANSLATE_NOOP("maxwell2_dialog", "When this ends, the calibration is saved and this pose becomes the center."),

    .step = QT_TRANSLATE_NOOP("maxwell2_dialog", "Step %1 of %2 — %3"),
    .nod_name = QT_TRANSLATE_NOOP("maxwell2_dialog", "up and down"),
    .turn_name = QT_TRANSLATE_NOOP("maxwell2_dialog", "left and right"),
    .tilt_name = QT_TRANSLATE_NOOP("maxwell2_dialog", "tilt"),
    .nod_headline = QT_TRANSLATE_NOOP("maxwell2_dialog", "Look UP, then down"),
    .nod_detail = QT_TRANSLATE_NOOP("maxwell2_dialog", "Keep repeating slowly, without turning or tilting your head, until the double beep."),
    .turn_headline = QT_TRANSLATE_NOOP("maxwell2_dialog", "Turn LEFT, then right"),
    .turn_detail = QT_TRANSLATE_NOOP("maxwell2_dialog", "Keep repeating slowly, without tilting your head, until the double beep."),
    .tilt_headline = QT_TRANSLATE_NOOP("maxwell2_dialog", "RIGHT ear to right shoulder, then left ear to left shoulder"),
    .tilt_detail = QT_TRANSLATE_NOOP("maxwell2_dialog", "Keep repeating slowly, without turning your head, until the double beep."),

    .done_headline = QT_TRANSLATE_NOOP("maxwell2_dialog", "Calibration saved and view centered"),
    .done_correction = QT_TRANSLATE_NOOP("maxwell2_dialog", "The axis was corrected by %1°."),
    .done_mismatch = QT_TRANSLATE_NOOP("maxwell2_dialog", "Difference between movements: %1°."),
    .failed_headline = QT_TRANSLATE_NOOP("maxwell2_dialog", "Nothing was saved"),
    .fail_too_small = QT_TRANSLATE_NOOP("maxwell2_dialog", "The \"%1\" movement was too small. Try again with a wider movement."),
    .fail_not_clean = QT_TRANSLATE_NOOP("maxwell2_dialog", "During \"%1\" your head moved on more than one axis. Try again, more slowly."),
    .fail_wrong_gesture = QT_TRANSLATE_NOOP("maxwell2_dialog",
                                            "During \"left and right\" your head did not turn about the vertical axis. "
                                            "Try again without tilting it."),
    .fail_mismatch = QT_TRANSLATE_NOOP("maxwell2_dialog",
                                       "\"Up and down\" and \"tilt\" do not agree. Start by looking UP, and start tilting toward "
                                       "your RIGHT shoulder."),
    .fail_no_data = QT_TRANSLATE_NOOP("maxwell2_dialog", "The headset stopped sending data."),
};
