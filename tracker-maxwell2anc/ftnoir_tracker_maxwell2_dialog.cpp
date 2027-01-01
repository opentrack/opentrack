/* Copyright (c) 2026, Hitashl
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */

#include "ftnoir_tracker_maxwell2.h"

#include <algorithm>
#include <cmath>

#include <QApplication>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>

// The texts live in maxwell2_texts.hpp and follow opentrack's language setting; nothing
// here is language-specific.

namespace
{

// opentrack freezes a module's window at the size it has when first shown, so the size is
// decided here: this wide, and at least this tall.
constexpr int window_width = 520;
constexpr int window_height = 636;
// Room for the longest calibration instruction.
constexpr int instructions_height = 132;

// `a` with a share `t` of `b` mixed in.
QColor mix(const QColor& a, const QColor& b, double t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t, a.blueF() + (b.blueF() - a.blueF()) * t);
}

QLabel* paragraph(QWidget* parent)
{
    auto* label = new QLabel(parent);
    label->setWordWrap(true);
    label->setTextFormat(Qt::RichText);
    label->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    return label;
}

} // namespace

maxwell2_dialog::maxwell2_dialog()
{
    setWindowTitle(QStringLiteral("Audeze Maxwell 2 ANC"));

    // opentrack runs with a light or a dark palette; pick colours that read on either.
    const QColor window = palette().color(QPalette::Window);
    const QColor foreground = palette().color(QPalette::WindowText);
    const bool dark = window.lightness() < 128;
    dim = mix(foreground, window, .38).name();
    good = QLatin1String(dark ? "#56d364" : "#1a7f37");
    bad = QLatin1String(dark ? "#e3b341" : "#9a6700");
    const QString panel = QStringLiteral("background: %1; border: 1px solid %2; border-radius: 5px;")
                              .arg(palette().color(QPalette::Base).name(), mix(window, foreground, .22).name());

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 12, 18, 12);
    layout->setSpacing(10);

    // --- connection status ---
    status_label = new QLabel(this);
    status_label->setObjectName(QStringLiteral("status"));
    status_label->setTextFormat(Qt::RichText);
    status_label->setStyleSheet(panel + QStringLiteral("padding: 5px 9px;"));
    layout->addWidget(status_label);

    // --- what the wearer has to know ---
    about_box = new QGroupBox(this);
    auto* about = new QVBoxLayout(about_box);
    about->setContentsMargins(12, 8, 12, 10);
    about->setSpacing(8);
    center_label = paragraph(about_box);
    warning_label = paragraph(about_box);
    saved_label = paragraph(about_box);
    about->addWidget(center_label);
    about->addWidget(warning_label);
    about->addWidget(saved_label);
    layout->addWidget(about_box);

    // --- calibration: what each one does, its button underneath, then the instructions ---
    calibration_box = new QGroupBox(this);
    auto* grid = new QGridLayout(calibration_box);
    grid->setContentsMargins(12, 8, 12, 12);
    grid->setHorizontalSpacing(20);
    grid->setVerticalSpacing(8);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);

    full_label = paragraph(calibration_box);
    quick_label = paragraph(calibration_box);
    grid->addWidget(full_label, 0, 0);
    grid->addWidget(quick_label, 0, 1);

    full_button = new QPushButton(calibration_box);
    quick_button = new QPushButton(calibration_box);
    for (QPushButton* button : { full_button, quick_button })
    {
        button->setObjectName(QStringLiteral("calibrate"));
        button->setMinimumSize(170, 28);
    }
    grid->addWidget(full_button, 1, 0, Qt::AlignHCenter);
    grid->addWidget(quick_button, 1, 1, Qt::AlignHCenter);
    connect(full_button, &QPushButton::clicked, this, [this] { calibration_clicked(true); });
    connect(quick_button, &QPushButton::clicked, this, [this] { calibration_clicked(false); });

    hint_label = paragraph(calibration_box);
    grid->addWidget(hint_label, 2, 0, 1, 2);

    calibration_label = new QLabel(calibration_box);
    calibration_label->setObjectName(QStringLiteral("calibration"));
    calibration_label->setWordWrap(true);
    calibration_label->setTextFormat(Qt::RichText);
    calibration_label->setAlignment(Qt::AlignCenter);
    calibration_label->setStyleSheet(panel + QStringLiteral("padding: 4px 12px;"));
    grid->addWidget(calibration_label, 3, 0, 1, 2);
    layout->addWidget(calibration_box);

    // --- close ---
    auto* bottom = new QHBoxLayout;
    close_button = new QPushButton(this);
    close_button->setMinimumWidth(90);
    bottom->addStretch(1);
    bottom->addWidget(close_button);
    layout->addLayout(bottom);
    connect(close_button, &QPushButton::clicked, this, &QWidget::close);

    retranslate();
    fit();

    connect(&timer, &QTimer::timeout, this, &maxwell2_dialog::refresh);
    timer.start(200);
}

void maxwell2_dialog::register_tracker(ITracker* t)
{
    tracker = static_cast<maxwell2_tracker*>(t);
    saved_result = tracker->status().result_id;
    refresh();
}

void maxwell2_dialog::unregister_tracker()
{
    tracker = nullptr;
    refresh();
}

// What the button said when it was clicked decides, not what the calibration is doing by now.
void maxwell2_dialog::calibration_clicked(bool full)
{
    if (!tracker || !just_changed.hasExpired())
        return;

    if (can_cancel)
        tracker->cancel_calibration();
    else
        tracker->start_calibration(full);
}

QString maxwell2_dialog::t(text which) const
{
    return QCoreApplication::translate("maxwell2_dialog", maxwell2_english.*which);
}

void maxwell2_dialog::retranslate()
{
    using l = maxwell2_texts;

    close_button->setText(t(&l::close));

    about_box->setTitle(t(&l::about_title));
    center_label->setText(t(&l::center_note));
    warning_label->setText(t(&l::warning));
    saved_label->setText(t(&l::saved_note));

    calibration_box->setTitle(t(&l::calibration_title));
    full_label->setText(t(&l::full_about));
    quick_label->setText(t(&l::quick_about));
    hint_label->setText(QStringLiteral("<span style=\"color:%1\">%2</span>").arg(dim, t(&l::follow_hint)));

    refresh();
}

// The texts differ in length from one language to the next. The window keeps its size and
// the instruction box takes whatever height is left over; the window only grows if a
// language (or a large system font) needs more room than there is.
void maxwell2_dialog::fit()
{
    ensurePolished();
    calibration_label->setFixedHeight(instructions_height);
    const int needed = layout()->totalMinimumHeightForWidth(window_width);
    const int height = std::max(window_height, needed);
    calibration_label->setFixedHeight(instructions_height + height - needed);
    setFixedSize(window_width, height);
}

// The instruction box: a small caption, what to do now in large type, the fine print and
// the seconds left. Any part may be empty.
QString maxwell2_dialog::instructions(const QString& caption, const QString& headline, const QString& detail, const QString& count, const QString& color) const
{
    const double size = font().pointSizeF() > 0 ? font().pointSizeF() : 9;
    QString html;

    if (!caption.isEmpty())
        html += QStringLiteral("<p align=\"center\" style=\"margin:0; color:%1\">%2</p>").arg(dim, caption);
    if (!headline.isEmpty())
        html += QStringLiteral("<p align=\"center\" style=\"margin:2px 0 0 0; font-size:%1pt; font-weight:600;%2\">%3</p>")
                    .arg(size * 1.45, 0, 'f', 1)
                    .arg(color.isEmpty() ? QString() : QStringLiteral(" color:%1;").arg(color), headline);
    if (!detail.isEmpty())
        html += QStringLiteral("<p align=\"center\" style=\"margin:4px 0 0 0\">%1</p>").arg(detail);
    if (!count.isEmpty())
        html += QStringLiteral("<p align=\"center\" style=\"margin:2px 0 0 0; font-size:%1pt; font-weight:600\">%2</p>").arg(size * 1.8, 0, 'f', 1).arg(count);
    return html;
}

void maxwell2_dialog::refresh()
{
    using l = maxwell2_texts;

    const auto set_status = [this](const QString& color, const QString& what)
    { status_label->setText(QStringLiteral("<span style=\"color:%1\">●</span>&nbsp;&nbsp;%2").arg(color, what.toHtmlEscaped())); };
    const auto set_idle = [this](text which)
    { calibration_label->setText(QStringLiteral("<p align=\"center\" style=\"color:%1\">%2</p>").arg(dim, t(which))); };

    // The running calibration's button cancels it; the other one waits.
    const auto set_buttons = [this](bool can_start, const QPushButton* running)
    {
        full_button->setText(t(running == full_button ? &l::cancel_button : &l::full_button));
        quick_button->setText(t(running == quick_button ? &l::cancel_button : &l::quick_button));
        full_button->setEnabled(can_start || running == full_button);
        quick_button->setEnabled(can_start || running == quick_button);
        // The second half of a double click must not undo the first.
        if (can_cancel != (running != nullptr))
            just_changed.setRemainingTime(QApplication::doubleClickInterval());
        can_cancel = running != nullptr;
    };

    if (!tracker)
    {
        set_status(dim, t(&l::status_stopped));
        set_idle(&l::idle_stopped);
        set_buttons(false, nullptr);
        return;
    }

    const maxwell2_status st = tracker->status();
    const QString link = t(st.dongle ? &l::link_dongle : &l::link_cable);

    switch (st.state)
    {
    case maxwell2_state::searching:
        set_status(dim, t(&l::status_searching));
        break;
    case maxwell2_state::waiting:
        set_status(bad, t(&l::status_waiting).arg(link));
        break;
    case maxwell2_state::tracking:
        set_status(good, t(&l::status_tracking).arg(link).arg(st.hz, 0, 'f', 0));
        break;
    }

    const bool busy = st.calibration == maxwell2_calibration::front || st.calibration == maxwell2_calibration::nod
                      || st.calibration == maxwell2_calibration::turn || st.calibration == maxwell2_calibration::tilt;
    set_buttons(st.state == maxwell2_state::tracking && !busy, !busy ? nullptr : st.steps > 1 ? full_button : quick_button);

    const QString seconds = QString::number((int)std::ceil(st.seconds_left));
    const auto step = [&](text name) { return t(&l::step).arg(st.step).arg(st.steps).arg(t(name)); };
    const auto gesture_name = [&]
    {
        switch (st.failed_gesture)
        {
        case maxwell2_calibration::turn:
            return t(&l::turn_name);
        case maxwell2_calibration::tilt:
            return t(&l::tilt_name);
        default:
            return t(&l::nod_name);
        }
    };

    switch (st.calibration)
    {
    case maxwell2_calibration::idle:
        set_idle(st.state == maxwell2_state::tracking ? &l::idle_ready : &l::idle_no_headset);
        break;

    case maxwell2_calibration::front:
    {
        text then = &l::front_then_done;
        switch (st.next)
        {
        case maxwell2_calibration::nod:
            then = &l::front_then_nod;
            break;
        case maxwell2_calibration::turn:
            then = &l::front_then_turn;
            break;
        case maxwell2_calibration::tilt:
            then = &l::front_then_tilt;
            break;
        default:
            break;
        }
        calibration_label->setText(instructions({}, t(&l::front_headline), t(then), seconds, {}));
        break;
    }

    case maxwell2_calibration::nod:
        calibration_label->setText(instructions(step(&l::nod_name), t(&l::nod_headline), t(&l::nod_detail), seconds, {}));
        break;

    case maxwell2_calibration::turn:
        calibration_label->setText(instructions(step(&l::turn_name), t(&l::turn_headline), t(&l::turn_detail), seconds, {}));
        break;

    case maxwell2_calibration::tilt:
        calibration_label->setText(instructions(step(&l::tilt_name), t(&l::tilt_headline), t(&l::tilt_detail), seconds, {}));
        break;

    case maxwell2_calibration::done:
    {
        QString detail = t(&l::done_correction).arg(st.correction, 0, 'f', 1);
        if (st.has_up)
            detail += QLatin1Char(' ') + t(&l::done_mismatch).arg(st.mismatch, 0, 'f', 1);
        calibration_label->setText(instructions({}, t(&l::done_headline), detail, {}, good));
        break;
    }

    case maxwell2_calibration::failed:
    {
        QString why;
        switch (st.failure)
        {
        case maxwell2_failure::too_small:
            why = t(&l::fail_too_small).arg(gesture_name());
            break;
        case maxwell2_failure::not_clean:
            why = t(&l::fail_not_clean).arg(gesture_name());
            break;
        case maxwell2_failure::wrong_gesture:
            why = t(&l::fail_wrong_gesture);
            break;
        case maxwell2_failure::mismatch:
            why = t(&l::fail_mismatch);
            break;
        default:
            why = t(&l::fail_no_data);
            break;
        }
        calibration_label->setText(instructions({}, t(&l::failed_headline), why, {}, bad));
        break;
    }
    }

    // Settings are written here because opentrack only saves them from the UI thread.
    if (st.result_id != saved_result)
    {
        saved_result = st.result_id;
        s.left_x = st.left.x;
        s.left_y = st.left.y;
        s.left_z = st.left.z;
        if (st.has_up)
        {
            s.up_x = st.up.x;
            s.up_y = st.up.y;
            s.up_z = st.up.z;
        }
        s.b->save();
    }
}
