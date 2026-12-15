#pragma once
#include "lattice/types.h"
#include "catalysis/processes.h"
#include "kmc/observer.h"
#include "physics/functions.h"
#include "physics/constants.h"
#include "physics/prefix.h"
#include "physics/units.h"
#include <array>
#include "utility/file.h"

#include <cstddef>
#include <filesystem>
#include <format>
#include <limits>
#include <string>
#include <utility>

namespace study::catalysis::analysis
{
    // Counts are initialized once and updated by the accepted reaction class.
    template <class Simulation_>
    class Coverage final : public kmc::Observer<Simulation_>
    {
        using Kinetics = typename Simulation_::Model::Kinetics;
        static constexpr bool nominal_time{ requires { Kinetics::arbitrary_time; }};

        struct ChannelInfo
        {
            ChannelId channel{};
            int co{}, oxygen{};
            std::string_view activity{};
        };

        using Channels = std::array<ChannelInfo, channel_count>;

        static constexpr std::string_view activity_name(ChannelId channel)
        {
            using enum process::Category;
            switch (channel)
            {
                case channel_id(adsorption, co): return "CO adsorption";
                case channel_id(adsorption, oxygen, oxygen): return "O2 adsorption";
                case channel_id(adsorption, co, oxygen): return "CO2 dissociation";
                case channel_id(desorption, co): return "CO desorption";
                case channel_id(desorption, oxygen, oxygen): return "O2 desorption";
                case channel_id(desorption, co, oxygen): return "CO2 production";
                default: return {};
            }
        }

        template <class Process_>
        static constexpr void add_channels(Channels& channels)
        {
            if constexpr (constexpr auto channel{ channel_id<Process_>() }; channel != no_channel)
                channels[channel] = {channel, Process_::population_change(co),
                    Process_::population_change(oxygen), activity_name(channel)};
            else
                []<class... Channels_>(std::tuple<Channels_...> const*, Channels& result) {
                    (add_channels<Channels_>(result), ...);
                }(static_cast<typename Process_::Channels const*>(nullptr), channels);
        }

        template <class... Processes_>
        static constexpr auto channels(kmc::Processes<Processes_...> const*)
        {
            Channels result{};
            (add_channels<Processes_>(result), ...);
            return result;
        }

        template <class... Processes_>
        static constexpr auto process_channels(kmc::Processes<Processes_...> const*)
        {
            return std::array{ channel_id<Processes_>()... };
        }

        using Processes = typename Simulation_::Model::Processes;
        static constexpr auto channels_{channels(static_cast<Processes const*>(nullptr))};
        static constexpr auto process_channels_{process_channels(static_cast<Processes const*>(nullptr))};

        static constexpr bool has_packed_channels = [] {
            for (auto channel : process_channels_)
                if (channel == no_channel)
                    return true;
            return false;
        }();

        static void apply_change(std::size_t& population, int change)
        {
            if (change < 0)
                population -= static_cast<std::size_t>(-change);
            else population += static_cast<std::size_t>(change);
        }

    public:
        explicit Coverage(std::filesystem::path const& path = {}) : root_{ path } {}

        std::string_view name() const override { return "coverage"; }
        bool observes_processed() const override { return true; }

        void initialize(Simulation_ const& sim) override
        {
            auto const& state{ sim.microstate() };
            sites_ = state.size();
            n_co_ = state.count(co);
            has_oxygen_ = state.species_table().contains(oxygen);
            n_o_ = has_oxygen_ ? state.count(oxygen) : 0;
            counts_ = {};
            if constexpr (has_packed_channels)
                kinetics_ = &sim.kinetics();
            start_ = sim.time();
            elapsed_ = {};
            if constexpr (not nominal_time)
                select_activity_unit(sim.rate_tree().rate_sum() / physics::constant::N_A);
            if (not root_.empty())
            {
                std::string header{"key:step,time/s,CO,O,vacant,CO_adsorption,CO_desorption,CO2_production,O2_adsorption,O2_desorption,CO_diffusion,O_diffusion,CO_adsorption/kat,CO_desorption/kat,CO2_production/kat,O2_adsorption/kat,O2_desorption/kat,CO2_dissociation,CO2_dissociation/kat\n"};
                if constexpr (nominal_time)
                {
                    header.replace(header.find("time/s"), 6, "time/au");
                    for (std::size_t pos{}; (pos = header.find("/kat", pos)) != std::string::npos;)
                        header.replace(pos, 4, "/impingement");
                }
                utility::file::write<utility::file::Type::csv>(root_ / name(), header);
            }
        }

        void observe_processed(kmc::event::Record const& event) override
        {
            auto identity{ process_channels_.at(event.process - 1) };
            if constexpr (has_packed_channels)
                if (identity == no_channel)
                {
                    const auto descriptor{ kinetics_->descriptor(event.class_key) };
                    if constexpr (std::same_as<typename Kinetics::Descriptor, ChannelId>)
                        identity = descriptor;
                    else
                        identity = descriptor.channel;
                }
            ++counts_[identity];
            const auto& channel{ channels_[identity] };
            apply_change(n_co_, channel.co);
            apply_change(n_o_, channel.oxygen);
        }

        double co_fraction() const noexcept { return fraction(n_co_); }
        double oxygen_fraction() const noexcept { return fraction(n_o_); }
        double vacancy_fraction() const noexcept { return fraction(sites_ - n_co_ - n_o_); }
        auto count(ChannelId channel) const noexcept { return counts_[channel]; }
        auto adsorbed() const noexcept { return count(channel_id(process::Category::adsorption, co)); }
        auto desorbed() const noexcept { return count(channel_id(process::Category::desorption, co)); }
        auto produced() const noexcept { return count(channel_id(process::Category::desorption, co, oxygen)); }

        void snapshot(Simulation_ const& sim) override
        {
            elapsed_ = physics::ensure<physics::Domain::non_negative>(sim.time() - start_);
            if (not root_.empty())
                utility::file::append<utility::file::Type::csv>(root_ / name(),
                    std::format("{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{}\n", sim.step(), sim.time().value(),
                        co_fraction(), oxygen_fraction(), vacancy_fraction(), adsorbed(), desorbed(), produced(),
                        count(channel_id(process::Category::adsorption, oxygen, oxygen)), count(channel_id(process::Category::desorption, oxygen, oxygen)),
                        count(channel_id(process::Category::diffusion, co)), count(channel_id(process::Category::diffusion, oxygen)),
                        reported_activity(adsorbed()), reported_activity(desorbed()), reported_activity(produced()),
                        reported_activity(count(channel_id(process::Category::adsorption, oxygen, oxygen))),
                        reported_activity(count(channel_id(process::Category::desorption, oxygen, oxygen))),
                        count(channel_id(process::Category::adsorption, co, oxygen)), reported_activity(count(channel_id(process::Category::adsorption, co, oxygen)))));
        }

        void describe(simulation::Observables& out) const override
        {
            using simulation::observable::Coordinate;
            auto& coverage{out.history("Coverage", "Site fraction")};
            coverage.default_coordinate = Coordinate::physical_time;
            coverage.curves.push_back({"CO", {}, {co_fraction()}});
            if (has_oxygen_) coverage.curves.push_back({"O", {}, {oxygen_fraction()}});
            coverage.curves.push_back({"Vacant", {}, {vacancy_fraction()}});
            auto& activity{nominal_time ? out.history("Mean activity", "Events per reactant impingement")
                : out.history("Mean activity", "Activity", activity_unit_)};
            activity.default_coordinate = Coordinate::physical_time;
            for (auto const& channel : channels_)
                if (not channel.activity.empty())
                    activity.curves.push_back({std::string{ channel.activity }, {},
                        { display_activity(count(channel.channel)) }});
        }

    private:
        double fraction(std::size_t count) const noexcept
        {
            return sites_ ? static_cast<double>(count) / sites_ : 0.;
        }
    public:
        // Total molar transformation rate for the simulated surface.
        physics::quantity::CatalyticActivity activity_rate(simulation::Step count) const noexcept
        {
            if (elapsed_ <= physics::quantity::Duration{})
                return physics::quantity::CatalyticActivity{ std::numeric_limits<double>::quiet_NaN() };
            return physics::Number{ static_cast<double>(count) } / physics::constant::N_A / elapsed_;
        }

    private:
        double reported_activity(simulation::Step count) const noexcept
        {
            if constexpr (nominal_time)
                return sites_ and elapsed_ > physics::quantity::Duration{} ? static_cast<double>(count) / sites_ / elapsed_.value()
                    : std::numeric_limits<double>::quiet_NaN();
            else return activity_rate(count).value();
        }

        double display_activity(simulation::Step count) const noexcept
        {
            if constexpr (nominal_time)
                return reported_activity(count);
            else return (activity_rate(count) / activity_scale_).value();
        }

        void select_activity_unit(physics::quantity::CatalyticActivity reference)
        {
            using namespace physics;
            using Activity = quantity::CatalyticActivity;
            // Fix the display unit for the whole session. Preserve the range
            // kat through qkat and use the shared SI prefix catalogue.
            auto selected{ Prefix::quecto };
            for (auto prefix : prefix::values)
            {
                const auto exponent{ std::to_underlying(prefix) };
                if (exponent > 0 or exponent % 3 != 0)
                    continue;
                if (reference >= Activity{ static_cast<double>(prefix::factor(prefix)) })
                {
                    selected = prefix;
                    break;
                }
            }
            activity_scale_ = Activity{ static_cast<double>(prefix::factor(selected)) };
            activity_unit_ = std::format("{}{}", prefix::symbol(selected), unit::symbol(Unit::katal));
        }

        Kinetics const* kinetics_{};
        std::size_t sites_{}, n_co_{}, n_o_{};
        bool has_oxygen_{};
        std::array<simulation::Step, channel_count> counts_{};
        kmc::Time start_{};
        physics::quantity::Duration elapsed_{};
        physics::quantity::CatalyticActivity activity_scale_{ 1. };
        std::string activity_unit_{"kat"};
        std::filesystem::path root_;
    };
}
