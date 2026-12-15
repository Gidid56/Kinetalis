#include "process.h"
#include "physics/physics.h"
#include <algorithm>
#include <stdexcept>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#include <powrprof.h>
#include <system_error>
#include <vector>
#if defined(_M_IX86) || defined(_M_X64)
#include <intrin.h>
#include <cstring>
#endif
#elif defined(__linux__)
#include <unistd.h>
#include <filesystem>
#include <fstream>
#include <set>
#include <tuple>
#include <limits>
#include <sstream>
#include <string>
#endif

namespace utility::process
{
    using namespace physics::unit::literals;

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
            result.memory = memory_status.ullTotalPhys;

        result.logical_processors = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
        // Match the ProcessorInformation buffer layout independently of SDK version.
        struct ProcessorPower
        {
            ULONG number, max_mhz, current_mhz, mhz_limit, max_idle_state, current_idle_state;
        };
        std::vector<ProcessorPower> frequencies(result.logical_processors);
        if (not frequencies.empty() and CallNtPowerInformation(ProcessorInformation, nullptr, 0,
            frequencies.data(), static_cast<ULONG>(frequencies.size() * sizeof(ProcessorPower))) == 0)
        {
            unsigned count{};
            for (auto const& frequency : frequencies)
            {
                result.max_clock = std::max(result.max_clock, (frequency.max_mhz * 1_MHz).as<Frequency>());
                if (frequency.current_mhz != 0)
                {
                    result.clock += (frequency.current_mhz * 1_MHz).as<Frequency>();
                    ++count;
                }
            }
            if (count != 0)
                result.clock = (result.clock / count).as<Frequency>();
        }

        DWORD bytes{};
        GetLogicalProcessorInformationEx(RelationAll, nullptr, &bytes);
        std::vector<unsigned char> topology(bytes);
        if (bytes != 0 and GetLogicalProcessorInformationEx(RelationAll,
            reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(topology.data()), &bytes))
        {
            for (DWORD offset{}; offset < bytes;)
            {
                auto const& entry{ *reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(
                    topology.data() + offset) };
                switch (entry.Relationship)
                {
                    case RelationProcessorPackage: ++result.sockets; break;
                    case RelationProcessorCore: ++result.physical_cores; break;
                    case RelationCache:
                        if (entry.Cache.Level >= 1 and entry.Cache.Level <= result.cache.size())
                            result.cache[entry.Cache.Level - 1] += entry.Cache.CacheSize;
                        break;
                    default: break;
                }
                if (entry.Size == 0)
                    break;
                offset += entry.Size;
            }
        }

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
            result.memory = static_cast<Byte>(pages) * page_size;

        std::set<unsigned> processors;
        unsigned frequency_count{};
        std::ifstream cpuinfo{ "/proc/cpuinfo" };
        for (std::string line; std::getline(cpuinfo, line); )
        {
            const auto colon{ line.find(':') };
            if (colon == std::string::npos)
                continue;
            if (result.processor.empty() and line.starts_with("model name"))
                result.processor = line.substr(colon + 1);
            if (line.starts_with("cpu MHz"))
            {
                double mhz{};
                if ((std::istringstream{ line.substr(colon + 1) } >> mhz) and mhz > 0)
                {
                    result.clock += (mhz * 1_MHz).as<Frequency>();
                    ++frequency_count;
                }
            }
            if (line.starts_with("processor"))
            {
                unsigned cpu{};
                if (std::istringstream{ line.substr(colon + 1) } >> cpu)
                    processors.insert(cpu);
            }
        }

        if (frequency_count != 0)
            result.clock = (result.clock / frequency_count).as<Frequency>();

        if (not processors.empty())
            result.logical_processors = static_cast<unsigned>(processors.size());

        std::set<int> packages;
        std::set<std::pair<int, int>> cores;
        std::set<std::tuple<unsigned, std::string, std::string>> caches;
        for (auto cpu : processors)
        {
            const auto root{ std::filesystem::path{ "/sys/devices/system/cpu" } /
                ("cpu" + std::to_string(cpu)) };
            double khz{};
            if ((std::ifstream{ root / "cpufreq/cpuinfo_max_freq" } >> khz) and khz > 0)
                result.max_clock = std::max(result.max_clock, (khz * 1_kHz).as<Frequency>());

            int package{}, core{};
            if ((std::ifstream{ root / "topology/physical_package_id" } >> package) and package >= 0)
            {
                packages.insert(package);
                if ((std::ifstream{ root / "topology/core_id" } >> core) and core >= 0)
                    cores.emplace(package, core);
            }

            for (unsigned index{}; ; ++index)
            {
                const auto cache{ root / "cache" / ("index" + std::to_string(index)) };
                unsigned level{};
                if (not (std::ifstream{ cache / "level" } >> level))
                    break;
                if (level == 0 or level > result.cache.size())
                    continue;

                std::string type, sharing;
                Byte size{};
                char unit{};
                if (not (std::ifstream{ cache / "type" } >> type) or
                    not (std::ifstream{ cache / "shared_cpu_list" } >> sharing) or
                    not (std::ifstream{ cache / "size" } >> size >> unit))
                    continue;

                if (unit == 'K')
                    size *= 1024;
                else if (unit == 'M')
                    size *= 1024 * 1024;
                else
                    continue;

                // Shared caches occur in the sysfs directory of every sharing CPU.
                if (caches.emplace(level, type, sharing).second)
                    result.cache[level - 1] += size;
            }
        }
        result.sockets = static_cast<unsigned>(packages.size());
        result.physical_cores = static_cast<unsigned>(cores.size());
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
            Byte kib{};
            std::string unit;
            if (not (value >> kib >> unit) or unit != "kB" or
                kib > std::numeric_limits<Byte>::max() / 1024)
                throw std::runtime_error{ "Invalid process memory value in /proc/self/status." };

            if (resident)
            {
                result.resident = kib * 1024;
                resident_found = true;
            }
            else
            {
                result.peak_resident = kib * 1024;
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
