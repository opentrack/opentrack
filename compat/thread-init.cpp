#include "thread-init.hpp"
#include <cfloat>
#include <cfenv>
#include <cstdint>
#ifdef _WIN32
#   include <QDebug>
#   include <windows.h>
#else
#   include <QThread>
#endif

#if defined __x86_64__ || defined _M_X64 || defined __SSE__ || defined _M_IX86_FP && _M_IX86_FP >= 1
#   define OTR_FP_MXCSR
#   include <pmmintrin.h>
#endif

#ifdef __MINGW32__
extern "C" __declspec(dllimport) unsigned __cdecl _controlfp(unsigned, unsigned);
#endif

namespace portable {

void set_fp_mask()
{
#if defined OTR_FP_MXCSR
    // Setting DAZ faults on CPUs without it, such as the Pentium III and early Pentium 4 steppings.
    _mm_setcsr(_mm_getcsr() | _MM_MASK_MASK | _MM_FLUSH_ZERO_ON | _MM_DENORMALS_ZERO_ON);
// ARM's FZ bit flushes denormal inputs as well as results.
#elif defined __aarch64__ || defined __arm64__
    std::uint64_t fpcr;
    __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
    __asm__ volatile("msr fpcr, %0" : : "r"(fpcr | std::uint64_t{1} << 24));
#elif defined __arm__ && defined __ARM_FP
    std::uint32_t fpscr;
    __asm__ volatile("vmrs %0, fpscr" : "=r"(fpscr));
    __asm__ volatile("vmsr fpscr, %0" : : "r"(fpscr | std::uint32_t{1} << 24));
#endif

#ifdef __APPLE__
#if defined __i386__ || defined __x86_64__
    fesetenv(FE_DFL_DISABLE_SSE_DENORMS_ENV);
#endif
#endif

#ifdef _WIN32
#   ifdef __clang__
#       pragma clang diagnostic push
#       pragma clang diagnostic ignored "-Wreserved-id-macro"
#   endif
#   ifndef _DN_FLUSH
#       define _DN_FLUSH 0x01000000
#   endif
#   ifndef _MCW_DN
#       define _MCW_DN 0x03000000
#   endif
#   ifdef __clang__
#       pragma clang diagnostic pop
#   endif
    _controlfp(_DN_FLUSH, _MCW_DN);
#endif
}

#ifdef _WIN32

#ifdef _MSC_VER
struct THREADNAME_INFO
{
    DWORD dwType;      // must be 0x1000
    LPCSTR szName;     // pointer to name (in user addr space)
    HANDLE dwThreadID; // thread ID (-1=caller thread)
    DWORD dwFlags;     // reserved for future use, must be zero
};

static inline
void set_curthread_name_old_(const char* name)
{
    HANDLE curthread = GetCurrentThread();
    THREADNAME_INFO info; // NOLINT(cppcoreguidelines-pro-type-member-init)
    info.dwType = 0x1000;
    info.szName = name;
    info.dwThreadID = curthread;
    info.dwFlags = 0;
    __try
    {
        static_assert(sizeof(info) % sizeof(unsigned) == 0);
        unsigned sz = sizeof(info)/sizeof(unsigned);
        RaiseException(0x406D1388, 0, sz, (const ULONG_PTR*)&info);
    }
    __except (EXCEPTION_CONTINUE_EXECUTION)
    {
    }
}

static inline
void set_curthread_name_old(const QString& name_)
{
    QByteArray str = name_.toLocal8Bit();
    const char* name = str.constData();

    set_curthread_name_old_(name);
}
#else

static inline void set_curthread_name_old(const QString&) {}

#endif

using SetThreadDescr_type = HRESULT (__stdcall *)(HANDLE, const wchar_t*);

static SetThreadDescr_type get_funptr()
{
    HMODULE module;
    if (GetModuleHandleExA(0, "kernel32.dll", &module))
        return (SetThreadDescr_type)GetProcAddress(module, "SetThreadDescription");
    else
        return nullptr;
}

static void set_curthread_name(const QString& name)
{
    static_assert(sizeof(wchar_t) == sizeof(decltype(*QString().utf16())));
    static const SetThreadDescr_type fn = get_funptr();

    if (fn)
        fn(GetCurrentThread(), (const wchar_t*)name.utf16());
    else
        set_curthread_name_old(name);
}

#else

static void set_curthread_name(const QString& name)
{
    QThread::currentThread()->setObjectName(name);
}

#endif

void init_curthread(const QString& name)
{
    set_curthread_name(name);
    set_fp_mask();
}

} // ns portable
