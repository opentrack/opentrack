/* Copyright (c) 2026, Hitashl
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 */

#include "maxwell_hid.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwctype>

// windows.h has to come first.
#include <windows.h>

#include <setupapi.h>
extern "C"
{
#include <hidsdi.h>
}

namespace maxwell
{

namespace
{

constexpr unsigned short vendor_id = 0x3329;
constexpr unsigned short pid_dongle = 0x4BA9;
constexpr unsigned short pid_headset = 0x4BAA;
constexpr unsigned short usage_page = 0xFF13;
constexpr unsigned short usage = 1;

constexpr unsigned char report_command = 0x06;
constexpr unsigned char report_quat = 0x0A;
constexpr unsigned char tracking_on = 0xBC;
constexpr unsigned char tracking_off = 0x3C;

struct collection
{
    unsigned short pid = 0, in_len = 0, out_len = 0;
    bool head_tracking = false;
};

// Reads the attributes of a HID collection through an already open handle.
bool describe(HANDLE h, collection& c)
{
    HIDD_ATTRIBUTES attrs{};
    attrs.Size = sizeof(attrs);
    if (!HidD_GetAttributes(h, &attrs) || attrs.VendorID != vendor_id)
        return false;

    PHIDP_PREPARSED_DATA preparsed = nullptr;
    if (!HidD_GetPreparsedData(h, &preparsed))
        return false;
    HIDP_CAPS caps{};
    const bool ok = HidP_GetCaps(preparsed, &caps) == HIDP_STATUS_SUCCESS;
    HidD_FreePreparsedData(preparsed);
    if (!ok)
        return false;

    c.pid = attrs.ProductID;
    c.in_len = caps.InputReportByteLength;
    c.out_len = caps.OutputReportByteLength;
    c.head_tracking = (c.pid == pid_dongle || c.pid == pid_headset) && caps.UsagePage == usage_page && caps.Usage == usage;
    return true;
}

bool contains_vendor(const wchar_t* path)
{
    std::wstring lower(path);
    std::transform(lower.begin(), lower.end(), lower.begin(), [](wchar_t ch) { return (wchar_t)std::towlower(ch); });
    return lower.find(L"vid_3329") != std::wstring::npos;
}

} // namespace

std::vector<candidate> enumerate()
{
    std::vector<candidate> ret;

    GUID guid;
    HidD_GetHidGuid(&guid);
    const HDEVINFO set = SetupDiGetClassDevsW(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (set == INVALID_HANDLE_VALUE)
        return ret;

    for (DWORD i = 0;; i++)
    {
        SP_DEVICE_INTERFACE_DATA iface{};
        iface.cbSize = sizeof(iface);
        if (!SetupDiEnumDeviceInterfaces(set, nullptr, &guid, i, &iface))
            break;

        DWORD size = 0;
        SetupDiGetDeviceInterfaceDetailW(set, &iface, nullptr, 0, &size, nullptr);
        if (size < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W))
            continue;

        std::vector<unsigned char> buf(size);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buf.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (!SetupDiGetDeviceInterfaceDetailW(set, &iface, detail, size, nullptr, nullptr))
            continue;
        if (!contains_vendor(detail->DevicePath))
            continue;

        // No access rights requested: this only queries the collection's attributes.
        const HANDLE h = CreateFileW(detail->DevicePath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        collection c;
        const bool ok = describe(h, c);
        CloseHandle(h);

        if (ok && c.head_tracking)
            ret.push_back({ detail->DevicePath, c.pid == pid_dongle });
    }

    SetupDiDestroyDeviceInfoList(set);

    // The dongle delivers fresh samples more consistently than the cable.
    std::stable_sort(ret.begin(), ret.end(), [](const candidate& a, const candidate& b) { return a.dongle && !b.dongle; });
    return ret;
}

void beep(unsigned hz, unsigned ms)
{
    Beep(hz, ms);
}

struct device::impl
{
    HANDLE handle = INVALID_HANDLE_VALUE;
    HANDLE ev_read = nullptr, ev_write = nullptr;
    OVERLAPPED ov_read{};
    bool read_pending = false;
    bool dongle = false;
    std::vector<unsigned char> in_buf, out_buf;

    read_result parse(DWORD len, float out[4]) const
    {
        if (len < 17 || in_buf[0] != report_quat)
            return read_result::other;

        float f[4];
        std::memcpy(f, in_buf.data() + 1, sizeof(f));
        const double norm = std::sqrt((double)f[0] * f[0] + (double)f[1] * f[1] + (double)f[2] * f[2] + (double)f[3] * f[3]);
        if (!(norm > .5 && norm < 1.5)) // also rejects NaN
            return read_result::other;
        for (int i = 0; i < 4; i++)
            out[i] = (float)(f[i] / norm);
        return read_result::quat;
    }
};

device::device() : p(std::make_unique<impl>())
{
    p->ev_read = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    p->ev_write = CreateEventW(nullptr, TRUE, FALSE, nullptr);
}

device::~device()
{
    close();
    if (p->ev_read)
        CloseHandle(p->ev_read);
    if (p->ev_write)
        CloseHandle(p->ev_write);
}

bool device::is_open() const
{
    return p->handle != INVALID_HANDLE_VALUE;
}
bool device::is_dongle() const
{
    return p->dongle;
}

bool device::open(const candidate& c)
{
    close();
    if (!p->ev_read || !p->ev_write)
        return false;

    // Shared access: Audeze's own software keeps working alongside.
    const HANDLE h = CreateFileW(c.path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                 FILE_FLAG_OVERLAPPED, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;

    collection info;
    if (!describe(h, info) || !info.head_tracking || info.in_len < 17 || info.out_len < 12)
    {
        CloseHandle(h);
        return false;
    }

    p->handle = h;
    p->dongle = c.dongle;
    p->in_buf.assign(info.in_len, 0);
    p->out_buf.assign(info.out_len, 0);
    p->read_pending = false;
    return true;
}

void device::close()
{
    if (!is_open())
        return;
    if (p->read_pending)
    {
        DWORD n = 0;
        CancelIoEx(p->handle, &p->ov_read);
        GetOverlappedResult(p->handle, &p->ov_read, &n, TRUE);
        p->read_pending = false;
    }
    CloseHandle(p->handle);
    p->handle = INVALID_HANDLE_VALUE;
}

read_result device::read(float out[4], unsigned timeout_ms)
{
    if (!is_open())
        return read_result::error;

    DWORD len = 0;

    if (!p->read_pending)
    {
        ResetEvent(p->ev_read);
        p->ov_read = {};
        p->ov_read.hEvent = p->ev_read;
        if (ReadFile(p->handle, p->in_buf.data(), (DWORD)p->in_buf.size(), &len, &p->ov_read))
            return p->parse(len, out);
        if (GetLastError() != ERROR_IO_PENDING)
            return read_result::error;
        p->read_pending = true;
    }

    switch (WaitForSingleObject(p->ev_read, timeout_ms))
    {
    case WAIT_OBJECT_0:
        break;
    case WAIT_TIMEOUT:
        return read_result::timeout;
    default:
        return read_result::error;
    }

    p->read_pending = false;
    if (!GetOverlappedResult(p->handle, &p->ov_read, &len, FALSE))
        return read_result::error;
    return p->parse(len, out);
}

bool device::set_tracking(bool on)
{
    if (!is_open())
        return false;

    const unsigned char command[] = {
        report_command, 0x09, (unsigned char)(p->dongle ? 0x80 : 0x00), 0x05, 0x5A, 0x05, 0x00, 0x00, 0x09,
        0x2E,           0x00, on ? tracking_on : tracking_off,
    };
    std::fill(p->out_buf.begin(), p->out_buf.end(), (unsigned char)0);
    std::memcpy(p->out_buf.data(), command, sizeof(command));

    OVERLAPPED ov{};
    ov.hEvent = p->ev_write;
    ResetEvent(p->ev_write);
    DWORD n = 0;

    if (WriteFile(p->handle, p->out_buf.data(), (DWORD)p->out_buf.size(), &n, &ov))
        return true;
    if (GetLastError() != ERROR_IO_PENDING)
        return false;
    if (WaitForSingleObject(p->ev_write, 500) != WAIT_OBJECT_0)
    {
        CancelIoEx(p->handle, &ov);
        GetOverlappedResult(p->handle, &ov, &n, TRUE);
        return false;
    }
    return !!GetOverlappedResult(p->handle, &ov, &n, FALSE);
}

} // namespace maxwell
