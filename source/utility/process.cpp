#include "process.h"
#include <stdexcept>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#include <system_error>
#if defined(_M_IX86) || defined(_M_X64)
#include <intrin.h>
#include <cstring>
#endif
#elif defined(__linux__)
#include <unistd.h>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#endif

namespace utility::process
{
    Hardware hardware()
    {
        Hardware result;
        result.logical_processors = std::thread::hardware_concurrency();

#if defined(_WIN32)
        char host[MAX_COMPUTERNAME_LENGTH + 1]{};
        DWORD size{ sizeof(host) };
        if (GetComputerNameA(host, &size))
            result.host.assign(host, size);

        MEMORYSTATUSEX memory_status{};
        memory_status.dwLength = sizeof(memory_status);
        if (GlobalMemoryStatusEx(&memory_status))
            result.memory_bytes = memory_status.ullTotalPhys;

#if defined(_M_IX86) || defined(_M_X64)
        int registers[4]{};
        __cpuid(registers, static_cast<int>(0x80000000u));
        if (static_cast<unsigned>(registers[0]) >= 0x80000004u)
        {
            char brand[49]{};
            for (unsigned leaf{ 0 }; leaf < 3; ++leaf)
            {
                __cpuid(registers, static_cast<int>(0x80000002u + leaf));
                std::memcpy(brand + 16 * leaf, registers, sizeof(registers));
            }
            result.processor = brand;
        }
#endif
#elif defined(__linux__)
        char host[256]{};
        if (gethostname(host, sizeof(host) - 1) == 0)
            result.host = host;

        const auto pages{ sysconf(_SC_PHYS_PAGES) };
        const auto page_size{ sysconf(_SC_PAGESIZE) };
        if (pages > 0 and page_size > 0)
            result.memory_bytes = static_cast<std::uint64_t>(pages) * page_size;

        std::ifstream cpuinfo{ "/proc/cpuinfo" };
        for (std::string line; std::getline(cpuinfo, line); )
            if (line.starts_with("model name"))
            {
                if (const auto colon{ line.find(':') }; colon != std::string::npos)
                    result.processor = line.substr(colon + 1);
                break;
            }
#endif

        if (const auto first{ result.processor.find_first_not_of(" \t") }; first != std::string::npos)
            result.processor = result.processor.substr(first,
                result.processor.find_last_not_of(" \t") - first + 1);
        else
            result.processor.clear();

        return result;
    }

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
