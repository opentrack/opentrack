#include "ftnoir_tracker_freepie-udp.h"
#include "api/plugin-api.hpp"
#include "compat/math.hpp"

#include <cinttypes>
#include <algorithm>
#include <cmath>

tracker_freepie::tracker_freepie() : pose { 0,0,0, 0,0,0 }
{
}

tracker_freepie::~tracker_freepie()
{
    requestInterruption();
    wait();
}

void tracker_freepie::run() {
#pragma pack(push, 1)
    struct {
        uint8_t pad1;
        uint8_t flags;
        float fl[12];
    } data;
#pragma pack(pop)

    static_assert(sizeof(data) == 50);

    enum F
    {
        flag_Raw = 1 << 0,
        flag_Orient = 1 << 1,
        Mask = flag_Raw | flag_Orient
    };

    while (!isInterruptionRequested())
    {
        int order[] =
        {
            std::clamp(*s.idx_x, 0, 2),
            std::clamp(*s.idx_y, 0, 2),
            std::clamp(*s.idx_z, 0, 2)
        };

        double orient[3] = {0, 0, 0};
        bool filled = false;

        while (sock.hasPendingDatagrams())
        {
            using t = decltype(data);
            t tmp {};
            const qint64 sz = sock.readDatagram(reinterpret_cast<char*>(&tmp), sizeof(data));

            int flags = tmp.flags & F::Mask;

            // skip malformed packets but keep reading; bailing out of the
            // loop here used to also throw away valid packets read before
            // a malformed one in the same batch
            if (sz < 2)
                continue;

            switch (flags)
            {
            case flag_Raw | flag_Orient:
                if (sz < (qint64)sizeof(data))
                    continue;
                for (int i = 0; i < 3; i++)
                    orient[i] = (double)tmp.fl[i+9];
            break;
            case flag_Orient:
                if (sz < 2 + 3 * (qint64)sizeof(float))
                    continue;
                for (int i = 0; i < 3; i++)
                    orient[i] = (double)tmp.fl[i];
            break;
            default: // raw-only or unknown
                continue;
            }

            filled = true;
            data = tmp;
        }

        if (filled)
        {
            constexpr int add_cbx[] =
            {
                0,
                90,
                -90,
                180,
                -180,
            };

            int add_indices[] = { s.add_yaw, s.add_pitch, s.add_roll };

            QMutexLocker foo(&mtx);

            constexpr double r2d = 180 / M_PI;

            for (int i = 0; i < 3; i++)
            {
                const int axis = order[i];
                const int add_idx = add_indices[i];
                int add = 0;
                if (add_idx >= 0 && add_idx < (int)std::size(add_cbx))
                    add = add_cbx[add_idx];
                pose[Yaw + i] = r2d * orient[axis] + add;
            }
        }

        usleep(4000);
    }
}

module_status tracker_freepie::start_tracker(QFrame*)
{
    // bind here so a busy port gets reported instead of silently not working,
    // and hand the socket to the thread before it starts using it
    if (!sock.bind(QHostAddress::Any, (unsigned short) s.port, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint))
        return error(tr("Can't bind socket -- %1").arg(sock.errorString()));

    sock.moveToThread(this);
    start();

    return status_ok();
}

void tracker_freepie::data(double *data)
{
    QMutexLocker foo(&mtx);

    data[Yaw] = pose[Yaw];
    data[Pitch] = pose[Pitch];
    data[Roll] = pose[Roll];
}

OPENTRACK_DECLARE_TRACKER(tracker_freepie, dialog_freepie, meta_freepie)
