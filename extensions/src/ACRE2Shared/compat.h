#pragma once

//#define NTDDI_VERSION NTDDI_WINXPSP3
//#define _WIN32_WINNT _WIN32_WINNT_WINXP
//#define WINVER _WIN32_WINNT_WINXP

#ifdef _DEBUG
    #define _ACRE_DEBUG_HEAP
#endif

#ifdef _MSC_VER
#pragma warning(disable : 4366)
#endif

#ifdef _WIN32
#define _WINSOCKAPI_ 
#define NOMINMAX
#include <Windows.h>
#include <winsock2.h>
#include <tchar.h>
#else
#include <algorithm>
#include <chrono>
#include <climits>
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <queue>
#include <thread>

using BYTE = std::uint8_t;
using BOOL = int;
using DWORD = std::uint32_t;
using SHORT = std::int16_t;
using HANDLE = void *;
using HMODULE = void *;
using LPVOID = void *;
using LPBYTE = BYTE *;
using HWAVEOUT = void *;
struct WAVEHDR {
    LPBYTE lpData;
    DWORD dwBufferLength;
};

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#ifndef NULL
#define NULL 0
#endif

#define INVALID_HANDLE_VALUE nullptr
#define MAX_PATH 260
#define _MAX_PATH MAX_PATH
#define MB_OK 0
#define MB_ICONINFORMATION 0
#define LPTR 0
#define LMEM_FIXED 0
#define LMEM_MOVEABLE 0

#define SPEAKER_FRONT_LEFT 0x1
#define SPEAKER_FRONT_RIGHT 0x2
#define SPEAKER_FRONT_CENTER 0x4
#define SPEAKER_LOW_FREQUENCY 0x8
#define SPEAKER_BACK_LEFT 0x10
#define SPEAKER_BACK_RIGHT 0x20
#define SPEAKER_FRONT_LEFT_OF_CENTER 0x40
#define SPEAKER_FRONT_RIGHT_OF_CENTER 0x80
#define SPEAKER_BACK_CENTER 0x100
#define SPEAKER_SIDE_LEFT 0x200
#define SPEAKER_SIDE_RIGHT 0x400
#define SPEAKER_TOP_CENTER 0x800
#define SPEAKER_TOP_FRONT_LEFT 0x1000
#define SPEAKER_TOP_FRONT_CENTER 0x2000
#define SPEAKER_TOP_FRONT_RIGHT 0x4000
#define SPEAKER_TOP_BACK_LEFT 0x8000
#define SPEAKER_TOP_BACK_CENTER 0x10000
#define SPEAKER_TOP_BACK_RIGHT 0x20000
#define SPEAKER_STEREO (SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT)
#define SPEAKER_5POINT1 (SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT | SPEAKER_FRONT_CENTER | SPEAKER_LOW_FREQUENCY | SPEAKER_SIDE_LEFT | SPEAKER_SIDE_RIGHT)
#define SPEAKER_7POINT1 (SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT | SPEAKER_FRONT_CENTER | SPEAKER_LOW_FREQUENCY | SPEAKER_BACK_LEFT | SPEAKER_BACK_RIGHT | SPEAKER_SIDE_LEFT | SPEAKER_SIDE_RIGHT)
#define MAXSHORT 32767
#define MINSHORT 32768

inline void Sleep(const DWORD milliseconds) {
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

inline int MessageBoxA(void *, const char *text, const char *, unsigned int) {
    std::fprintf(stderr, "%s\n", text ? text : "");
    return 0;
}

inline void CoInitializeEx(void *, unsigned long) {}
inline void CoUninitialize() {}
inline DWORD GetLastError() { return errno; }
inline void *LocalAlloc(unsigned int, size_t size) { return std::calloc(1, size); }
inline void LocalFree(void *ptr) { std::free(ptr); }
inline void *LocalReAlloc(void *ptr, size_t size, unsigned int) { return std::realloc(ptr, size); }
inline int fopen_s(FILE **file, const char *filename, const char *mode) {
    *file = std::fopen(filename, mode);
    return *file == nullptr ? errno : 0;
}
inline int strncpy_s(char *destination, size_t destinationSize, const char *source, size_t count) {
    if (destination == nullptr || destinationSize == 0) {
        return EINVAL;
    }
    const size_t copyCount = std::min(destinationSize - 1, count);
    std::strncpy(destination, source, copyCount);
    destination[copyCount] = '\0';
    return 0;
}
inline int strcat_s(char *destination, size_t destinationSize, const char *source) {
    const size_t used = std::strlen(destination);
    if (used >= destinationSize) {
        return ERANGE;
    }
    std::strncat(destination, source, destinationSize - used - 1);
    return 0;
}
inline int vsprintf_s(char *buffer, size_t size, const char *format, va_list args) {
    return std::vsnprintf(buffer, size, format, args);
}
#define _snprintf_s(buffer, size, count, ...) std::snprintf(buffer, size, __VA_ARGS__)

namespace Concurrency {
    template <typename T>
    class concurrent_queue {
    public:
        void push(const T &value) {
            std::lock_guard<std::mutex> guard(m_mutex);
            m_queue.push(value);
        }

        bool try_pop(T &value) {
            std::lock_guard<std::mutex> guard(m_mutex);
            if (m_queue.empty()) {
                return false;
            }
            value = m_queue.front();
            m_queue.pop();
            return true;
        }

        void clear() {
            std::lock_guard<std::mutex> guard(m_mutex);
            std::queue<T> empty;
            std::swap(m_queue, empty);
        }

    private:
        std::mutex m_mutex;
        std::queue<T> m_queue;
    };
}
#endif

#include <stdio.h>
#include <time.h>


#ifdef _ACRE_DEBUG_HEAP
    #define _CRTDBG_MAP_ALLOC
    #include <assert.h>
    #include <crtdbg.h>
#endif

/*
// only pragma lib the non-lib builds
#ifndef _LIB
    #pragma comment(lib, "ws2_32.lib")
    #pragma comment(lib, "advapi32.lib")

    #ifdef _WIN64 
    #pragma comment(lib, "..\\..\\ACRE2Shared\\bin\\ACRE2Shared_x64.lib")
    #else
    #pragma comment(lib, "..\\..\\ACRE2Shared\\bin\\ACRE2Shared_x86.lib")
    #endif

#ifndef _NOCORE
    #ifdef _WIN64 
    #pragma comment(lib, "..\\..\\ACRE2Core\\bin\\ACRE2Core_x64.lib")
    #else
    #pragma comment(lib, "..\\..\\ACRE2Core\\bin\\ACRE2Core_x86.lib")
    #endif
#endif
#endif
    */
//#include "Exception.h"
#include "_CONSTANTS.h"
