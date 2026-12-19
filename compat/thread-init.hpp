#pragma once
#include "export.hpp"
#include <QString>
namespace portable {
    // Call it first in every new thread. Windows starts each thread with the default FP mode.
    OTR_COMPAT_EXPORT void init_curthread(const QString& name);
    OTR_COMPAT_EXPORT void set_fp_mask();
}
