#include "process.h"
#include <stdexcept>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#include <system_error>
#elif defined(__linux__)
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#endif

namespace utility::process
{
    Memory memory()
    {
#if defined(_WIN32)
        PROCESS_MEMORY_COUNTERS counters{};
        counters.cb = static_cast<DWORD>(sizeof(counters));
        if (not GetProcessMemoryInfo(GetCurrentProcess(), &counters, counters.cb))
            throw std::system_error{ static_cast<int>(GetLastError()), std::system_category(),
                "GetProcessMemoryInfo" };
        return { counters.WorkingSetSize, counters.PeakWorkingSetSize };
#elif defined(__linux__)
        std::ifstream status{ "/proc/self/status" };
        Memory result{};
        bool resident_found{}, peak_found{};

        for (std::string line; std::getline(status, line); )
        {
            const bool resident{ line.starts_with("VmRSS:") };
            const bool peak{ line.starts_with("VmHWM:") };
            if (not resident and not peak)
                continue;

            std::istringstream value{ line.substr(6) };
            std::size_t kib{};
            std::string unit;
            if (not (value >> kib >> unit) or unit != "kB" or
                kib > std::numeric_limits<std::size_t>::max() / 1024)
                throw std::runtime_error{ "Invalid process memory value in /proc/self/status." };

            if (resident)
            {
                result.resident_bytes = kib * 1024;
                resident_found = true;
            }
            else
            {
                result.peak_resident_bytes = kib * 1024;
                peak_found = true;
            }
            if (resident_found and peak_found)
                return result;
        }
        throw std::runtime_error{ "Cannot read process memory from /proc/self/status." };
#else
        throw std::runtime_error{ "Process memory measurement is unsupported on this platform." };
#endif
    }
}
