#include "pch.h"

#include "electrochemistry.h"

#include "kmc/simulation.h"
#include "utility/file.h"

using namespace utility::file;
using enum utility::file::Type;

using namespace studies::dealloying::analysis;

void Electrochemistry::observe_processed(kmc::event::Record const& record)
{
    auto const event{ Model::ProcessesType::categories().at(record.process - 1) };

    if (auto const charge{ charge_transfer(event) }; charge != 0)
    {
        charge_transfers_[event] += charge;
    }
}

void Electrochemistry::initialize(SimulationType const&)
{
    charge_transfers_.fill(0);
    last_data_ = {};
    last_time_.reset();

    if (root_.empty()) return;
    std::string header{ "key:step,time/s" };

    for (auto& event : events)
        std::format_to(
            std::back_inserter(header),
            ",{0}_charge_transfer,{0}_interval_current/A",
            magic_enum::enum_name(event));

    write<csv>((root_ / name()), header += '\n');
}

void Electrochemistry::snapshot(SimulationType const& kmc)
{
    if (last_time_)
    {
        Electrochemistry::Data now{ .charge_transfers = charge_transfers_ };

        if (kmc.time() <= *last_time_)
            throw std::logic_error{ "Electrochemistry snapshots require increasing simulation time." };

        auto time_delta{ kmc.time() - *last_time_ };

        for (auto event : magic_enum::enum_values<Event>())
        {
            auto charge_delta{ charge_transfers_[event] - last_data_.charge_transfers[event] };
            now.currents[event] = physics::constant::e * charge_delta / time_delta;
        }

        last_data_ = std::move(now);
    }
    last_time_ = kmc.time();

    if (root_.empty()) return;
    std::string line{ std::format("{},{:v:}", kmc.step(), kmc.time()) };

    for (auto event : events)
    {
        std::format_to(
            std::back_inserter(line),
            ",{},{:v:}",
            last_data_.charge_transfers[event],
            last_data_.currents[event]);
    }

    append<csv>((root_ / name()), line += '\n');
}

