/* Copyright (c) 2026, Hitashl
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */

// Audeze Maxwell 2 ANC: wire quaternion -> opentrack yaw/pitch/roll.
//
// Report 0x0A carries a unit quaternion (w, x, y, z): the rotation from the sensor's own
// frame to a world frame with z up (gravity) and an arbitrary heading. The sensor sits at
// an odd angle inside the headset, so the head's axes are not the sensor's axes.
//
// Measured on a worn headset (2026-11-14): the same head movement gives the same sensor-frame
// rotation axis whichever way the wearer faces, the three axes are mutually perpendicular and
// right-handed, and the head's "up" maps to world (0, 0, 1) in every rest pose. Reading the
// floats as (x, y, z, w) fails those checks.
//
// The head frame used here: x forward, y left, z up.

#pragma once

#include <cmath>
#include <numbers>

namespace maxwell
{

constexpr double rad_to_deg = 180 / std::numbers::pi;

struct quat
{
    double w = 1, x = 0, y = 0, z = 0;
};

struct vec3
{
    double x = 0, y = 0, z = 0;
};

inline quat conj(const quat& q)
{
    return { q.w, -q.x, -q.y, -q.z };
}

// Hamilton product: apply b first, then a.
inline quat mul(const quat& a, const quat& b)
{
    return {
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
    };
}

inline double dot(const vec3& a, const vec3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline vec3 cross(const vec3& a, const vec3& b)
{
    return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

inline vec3 normalized(const vec3& v)
{
    const double n = std::sqrt(dot(v, v));
    return { v.x / n, v.y / n, v.z / n };
}

inline vec3 rotate(const quat& q, const vec3& v)
{
    const quat r = mul(mul(q, { 0, v.x, v.y, v.z }), conj(q));
    return { r.x, r.y, r.z };
}

// The four floats of report 0x0A, already normalised.
inline quat from_wire(const float f[4])
{
    return { f[0], f[1], f[2], f[3] };
}

// The head's "left" and "up" axes in sensor coordinates.
//
// These are not constants of the hardware: the headset fixes its sensor frame from the pose
// it is in when it powers on. Powered on while lying on a desk, the axes come out somewhere
// else and stay there until the next power cycle (checked by the wearer, 2026-11-14). The
// tracker's calibration measures them and stores them in opentrack's settings (see `gesture`).
//
// The defaults are meant for a headset powered on while worn. "Up" is then the sensor's z,
// which is also what the maxwell2-ht and max2osc projects found. "Left" is the result of
// the one calibration that came out level (no z component), presumably taken after such a
// power-on. Expect several degrees of error until the wearer calibrates.
constexpr vec3 default_mount_left{ -0.6653, 0.7466, 0.0 };
constexpr vec3 default_mount_up{ 0.0, 0.0, 1.0 };

// `v` without its component along the unit vector `axis`.
inline vec3 reject(const vec3& v, const vec3& axis)
{
    const double d = dot(v, axis);
    return { v.x - d * axis.x, v.y - d * axis.y, v.z - d * axis.z };
}

// The head's axes in sensor coordinates.
struct head_frame
{
    vec3 forward, left, up;
};

// Head axes for a reference pose `zero` (the pose opentrack centres on).
// "Up" comes from gravity rather than from the calibration, so the yaw axis stays vertical
// however the headband happens to sit; `mount_left` only supplies the heading.
inline head_frame frame_at(const quat& zero, const vec3& mount_left, const vec3& mount_up)
{
    vec3 up = rotate(conj(zero), { 0, 0, 1 });
    vec3 left = reject(mount_left, up);

    // Centred with the head lying on its side: gravity says nothing about the heading.
    if (dot(left, left) < .2 * .2)
    {
        up = mount_up;
        left = reject(mount_left, up);
    }

    left = normalized(left);
    return { cross(left, up), left, up };
}

// Angle between two unit vectors, in degrees.
inline double angle_deg(const vec3& a, const vec3& b)
{
    const double d = dot(a, b);
    return std::acos(d < -1 ? -1 : d > 1 ? 1 : d) * rad_to_deg;
}

// Axis times angle (radians) of a unit quaternion, taking the short way round.
inline vec3 rotation_vector(quat r)
{
    if (r.w < 0)
        r = { -r.w, -r.x, -r.y, -r.z };
    const double s = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z);
    if (s < 1e-9)
        return {};
    const double k = 2 * std::atan2(s, r.w) / s;
    return { r.x * k, r.y * k, r.z * k };
}

// Finds the axis a nodding head turns about: the principal axis of the rotation vectors
// seen while the wearer looks up and down. That axis is the head's left-right axis.
class nod_fit
{
    double c[3][3]{};
    unsigned n = 0;

public:
    void add(const vec3& v)
    {
        const double a[3] = { v.x, v.y, v.z };
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                c[i][j] += a[i] * a[j];
        n++;
    }

    // Typical size of the movement, in degrees.
    double amplitude() const { return n ? std::sqrt((c[0][0] + c[1][1] + c[2][2]) / n) * rad_to_deg : 0; }

    // `purity` is the share of the movement that is about `axis`: 1 for a perfect nod.
    // The sign of `axis` is arbitrary.
    bool solve(vec3& axis, double& purity) const
    {
        const double trace = c[0][0] + c[1][1] + c[2][2];
        if (n < 30 || !(trace > 0))
            return false;

        // Power iteration, started from the largest row so it cannot begin orthogonal to the answer.
        int row = 0;
        for (int i = 1; i < 3; i++)
            if (c[i][i] > c[row][row])
                row = i;
        vec3 v = normalized({ c[row][0], c[row][1], c[row][2] });

        for (int k = 0; k < 64; k++)
        {
            const vec3 w{ c[0][0] * v.x + c[0][1] * v.y + c[0][2] * v.z, c[1][0] * v.x + c[1][1] * v.y + c[1][2] * v.z,
                          c[2][0] * v.x + c[2][1] * v.y + c[2][2] * v.z };
            if (!(dot(w, w) > 0))
                return false;
            v = normalized(w);
        }

        const vec3 cv{ c[0][0] * v.x + c[0][1] * v.y + c[0][2] * v.z, c[1][0] * v.x + c[1][1] * v.y + c[1][2] * v.z,
                       c[2][0] * v.x + c[2][1] * v.y + c[2][2] * v.z };
        axis = v;
        purity = dot(v, cv) / trace;
        return true;
    }
};

// One calibration gesture: the wearer starts from a rest pose looking straight ahead and
// swings the head back and forth about one axis (nodding, turning or tilting).
class gesture
{
    quat ref;
    vec3 up_;
    bool horizontal = false;
    nod_fit fit;
    vec3 first;
    bool have_first = false;

public:
    // `rest` is the pose at the start. With `horizontal_only`, the part of the movement
    // about the vertical is ignored: right for nods and tilts, wrong for turns.
    void begin(const quat& rest, bool horizontal_only)
    {
        *this = {};
        ref = rest;
        up_ = rotate(conj(rest), { 0, 0, 1 });
        horizontal = horizontal_only;
    }

    void add(const quat& sample)
    {
        vec3 v = rotation_vector(mul(conj(ref), sample));
        if (horizontal)
            v = reject(v, up_);
        fit.add(v);

        // Where the head went first tells the two directions of the axis apart.
        constexpr double threshold = 8 / rad_to_deg;
        if (!have_first && dot(v, v) > threshold * threshold)
        {
            first = v;
            have_first = true;
        }
    }

    // Gravity's "up" at the rest pose, in sensor coordinates.
    const vec3& up() const { return up_; }
    double amplitude() const { return fit.amplitude(); }

    // The axis of the gesture, signed so that its first swing was a positive rotation.
    bool solve(vec3& axis, double& purity) const
    {
        if (!have_first || !fit.solve(axis, purity))
            return false;
        if (dot(axis, first) < 0)
            axis = { -axis.x, -axis.y, -axis.z };
        return true;
    }
};

// The head's left axis from two independent readings of the heading: a nod that started
// upward (a rotation about minus left) and a tilt that started toward the right shoulder
// (a rotation about forward). `mismatch` is the angle between the two readings, in degrees.
inline vec3 left_from_gestures(const vec3& nod_axis, const vec3& tilt_axis, const vec3& up, double& mismatch)
{
    const vec3 a = normalized(reject({ -nod_axis.x, -nod_axis.y, -nod_axis.z }, up));
    const vec3 b = normalized(cross(up, normalized(reject(tilt_axis, up)))); // up x forward = left
    mismatch = angle_deg(a, b);
    return normalized({ a.x + b.x, a.y + b.y, a.z + b.z });
}

// Rotation from the `zero` pose to `q`, expressed in the head frame at the zero pose.
inline quat relative_head(const quat& zero, const quat& q, const head_frame& f)
{
    const quat r = mul(conj(zero), q);
    const vec3 v{ r.x, r.y, r.z };
    return { r.w, dot(v, f.forward), dot(v, f.left), dot(v, f.up) };
}

struct angles
{
    double yaw = 0, pitch = 0, roll = 0; // degrees
};

// opentrack's convention (see tracker-rift-140 and tracker-steamvr):
//   yaw   positive turning the head right
//   pitch positive looking up
//   roll  positive tilting toward the left shoulder
inline angles to_opentrack(const quat& h)
{
    // Where the head's forward and left axes point after the rotation.
    const double r00 = 1 - 2 * (h.y * h.y + h.z * h.z);
    const double r10 = 2 * (h.x * h.y + h.w * h.z);
    const double r20 = 2 * (h.x * h.z - h.w * h.y);
    const double r21 = 2 * (h.y * h.z + h.w * h.x);
    const double r22 = 1 - 2 * (h.x * h.x + h.y * h.y);

    const double yaw_left = std::atan2(r10, r00);
    const double pitch_up = std::asin(r20 < -1 ? -1 : r20 > 1 ? 1 : r20);
    const double roll_right = std::atan2(r21, r22);

    return { -yaw_left * rad_to_deg, pitch_up * rad_to_deg, -roll_right * rad_to_deg };
}

} // namespace maxwell
