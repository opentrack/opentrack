/* Copyright (c) 2026, Hitashl
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */

// Audeze Maxwell 2 ANC head tracking over USB HID (Win32, no Qt).
//
//   Interface  vendor 0x3329, usage page 0xFF13, usage 1
//              product 0x4BA9 = wireless dongle, 0x4BAA = headset on its USB cable
//   Enable     output report 06 09 RR 05 5A 05 00 00 09 2E 00 VV, zero padded
//              RR routes the command: 80 through the dongle, 00 on the cable
//              VV is the head-tracking register (0x092E): BC = stream on, 3C = stream off
//   Data       input report 0A + 4 x float32 LE, a unit quaternion (w, x, y, z), about 60 Hz
//
// set_tracking() is the only thing this code ever writes to the headset.
//
// Audeze does not document this protocol. It was worked out by the community; this code is
// written from scratch from what these projects found:
//   max2osc       https://github.com/migwag/max2osc      (Michael G Wagner, MIT)
//   maxwell2-ht   https://github.com/migwag/maxwell2-ht  (Michael G Wagner, MIT)
//   maxwell-3d    https://github.com/TryCatch2022/maxwell-3d  (TryCatch2022)
// How the quaternion maps onto the head (see orientation.hpp) was measured for this tracker.

#pragma once

#include <memory>
#include <string>
#include <vector>

namespace maxwell
{

struct candidate
{
    std::wstring path;
    bool dongle = false;
};

// Every head-tracking interface present, dongle first.
std::vector<candidate> enumerate();

// A tone on the default audio output (normally the headset). Blocks for `ms`.
void beep(unsigned hz, unsigned ms);

enum class read_result
{
    quat,
    other,
    timeout,
    error
};

class device final
{
public:
    device();
    ~device();
    device(const device&) = delete;
    device& operator=(const device&) = delete;

    bool open(const candidate& c);
    void close();
    bool is_open() const;
    bool is_dongle() const;

    // Waits up to timeout_ms for an input report. On read_result::quat, `out` holds the
    // four floats in wire order, normalised. read_result::error means the device is gone.
    read_result read(float out[4], unsigned timeout_ms);

    // Switches the headset's orientation stream on or off.
    bool set_tracking(bool on);

private:
    struct impl;
    std::unique_ptr<impl> p;
};

} // namespace maxwell
