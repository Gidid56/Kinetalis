#include "pch.h"

#include "regime.h"

#include "kmc/simulation.h"
#include "physics/equations/geometry.h"
#include "utility/file.h"

using physics::Fraction;

using namespace utility::file;
using enum utility::file::Type;

using namespace studies::dealloying;
using namespace studies::dealloying::analysis;
using namespace physics::equations;
using enum Phases::Phase;

std::string Regime::settings() const
{
    auto format_conditions = [](Condition conditions) {
        return conditions == Condition::none ? std::string{ magic_enum::enum_name(conditions) }
                                             : magic_enum::enum_flags_name(conditions);
    };
    auto text = std::format(
        "stop_conditions = {}\n"
        "marker_conditions = {}\n",
        format_conditions(stop_conditions_),
        format_conditions(marker_conditions_));

    auto append_parameters = [&](std::string_view name, auto const& parameters) {
        bool first{ true };
        for (auto condition : magic_enum::enum_values<Condition>())
            if (auto const& value{ parameters[condition] })
            {
                if (first)
                {
                    text += std::format("{}:\n", name);
                    first = false;
                }
                text += std::format("  {} = {}\n", condition, *value);
            }
    };

    append_parameters("thresholds", thresholds_);
    append_parameters("lookback_periods", lookback_periods_);
    text += std::format("save_lattice = {}\n", save_lattice_);

    return text;
}

void Regime::initialize(Simulation const& kmc)
{
    phases_.initialize(kmc);
    surface_.initialize(kmc);
    event_flux_.initialize(kmc);

    auto const& crystal{ kmc.microstate() };
    const auto x0{crystal.fraction(chemistry::Element::Au).value()};
    passivation_factor_.reset();
    if (x0 < 1.0)
        passivation_factor_ = x0 / (1.0 - x0);
    lattice_volume_ = crystal.geometry().shape().volume();
    max_surface_excess_ = std::numeric_limits<double>::lowest();

    observer_conditions_ = marker_conditions_ | stop_conditions_;
    reached_conditions_ = {};

    snapshots_ = {};
    history_.clear();
}

void Regime::observe_selected(kmc::event::Record const& record)
{
    if (record.outcome != kmc::event::Outcome::accepted) return;
    phases_.observe_selected(record);
    surface_.observe_selected(record);
}

void Regime::observe_processed(kmc::event::Record const& record)
{
    phases_.observe_processed(record);

    surface_.observe_processed(record);
    if ((observer_conditions_ & Condition::arrested) != Condition::none)
        event_flux_.observe_processed(record);
}

auto Regime::lookback_start_step(Condition condition) const
{
    auto const fraction{ lookback_periods_.at(condition).value().value() };

    return (1.0 - fraction) * phases_.last_data().step;
}

bool Regime::has_lookback(Condition condition) const
{
    return not history_.empty() and history_.front().step <= lookback_start_step(condition);
}

auto Regime::lookback(Condition condition) const
{
    auto const first_step{ lookback_start_step(condition) };

    return history_ | std::views::drop_while([first_step](Phases::Data const& data) {
        return data.step < first_step;
    });
}

void Regime::snapshot(Simulation const& kmc)
{
    phases_.snapshot(kmc);
    surface_.snapshot(kmc);
    if ((observer_conditions_ & Condition::arrested) != Condition::none)
        event_flux_.snapshot(kmc);

    auto const pore_volume{ lattice_volume_ * phases_.fraction(pore) };
    const auto radius_to_length{sphere::radius(pore_volume) / phases_.correlation_length(pore)};
    const auto surface_excess{radius_to_length * 4. / 3. - 1.0};
    if (surface_excess > max_surface_excess_)
        max_surface_excess_ = surface_excess.value();

    for (auto const condition : magic_enum::enum_values<Condition>())
        if ((marker_conditions_ & condition) != Condition::none)
            if (not has_reached(condition) and meets(condition, radius_to_length.value()))
                record(condition);

    std::optional<Fraction> max_lookback;
    for (auto const& period : lookback_periods_)
        if (period and (not max_lookback or *period > *max_lookback))
            max_lookback = period;

    if (not max_lookback)
        return;

    history_.emplace_back(phases_.last_data());

    while (history_.front().step < physics::complement(*max_lookback).value() * history_.back().step)
        history_.pop_front();

}

void Regime::finalize(Simulation const& kmc)
{
    if (not has_reached(stop_conditions_))
        if (not snapshots_[Condition::none])
        {
            auto data{ phases_.last_data() };
            // The geometry is unchanged after a rejected event, but the
            // terminal time may be later than the last accepted-step snapshot.
            data.time = kmc.time();
            snapshots_[Condition::none] = std::move(data);
        }

    if (root_.empty()) return;
    std::string text{ "key:condition,step,time/s" };

    for (auto const phase : Phases::active_phases)
        std::format_to(std::back_inserter(text), ",{0}_fraction,{0}_correlation_length/nm", phase);

    text += '\n';

    for (auto condition : magic_enum::enum_values<Condition>())
    {
        auto const& snapshot{ snapshots_[condition] };
        if (not snapshot)
            continue;

        auto const& data{ *snapshot };
        std::format_to(
            std::back_inserter(text),
            "{},{},{:v:}",
            magic_enum::enum_name(condition),
            data.step,
            data.time);

        for (auto const phase : Phases::active_phases)
            std::format_to(
                std::back_inserter(text),
                ",{},{:v:nm}",
                data.fractions.at(phase),
                data.correlation_lengths.at(phase));

        text += '\n';
    }

    write<csv>(root_ / "regimes", text);

    std::string text2{ "key:condition,excess\n" };

    std::format_to(std::back_inserter(text2), "final,{}", max_surface_excess_);

    write<csv>(root_ / "surface_excess", text2);
}

bool Regime::meets(Condition condition, double radius_to_length) const
{
    switch (condition)
    {
        case Condition::bifurcated: return radius_to_length > thresholds_.at(Condition::bifurcated).value();
        case Condition::porous: return is_porous();
        case Condition::coarsening: return is_coarsening();
        case Condition::passivated: return is_passivated();
        case Condition::arrested: return is_arrested();
        default: return false;
    }
}

bool Regime::is_porous() const
{
    return phases_.fraction(pristine) < thresholds_.at(Condition::porous).value();
}

bool Regime::is_coarsening() const
{
    if (not has_reached(Condition::porous) or not has_lookback(Condition::coarsening))
        return false;

    auto const current_length{ phases_.correlation_length(solid) };

    return std::ranges::all_of(
        lookback(Condition::coarsening),
        [current_length](Phases::Data const& previous) {
            return current_length >= previous.correlation_lengths.at(solid);
        });
}

bool Regime::is_passivated() const
{
    auto const pore_sites{ static_cast<double>(phases_.count(pore)) };
    auto const surface_sites{ static_cast<double>(surface_.sites()) };

    if (not passivation_factor_ or surface_sites == 0.0)
        return false;

    auto const passivation_fraction{ *passivation_factor_ * pore_sites / surface_sites };

    return passivation_fraction >= thresholds_.at(Condition::passivated).value();
}

bool Regime::is_arrested() const
{
    if (auto relative_dissolution_flux{ event_flux_.relative_flux(Event::dissolution) })
        return *relative_dissolution_flux < thresholds_.at(Condition::arrested).value();

    return false;
}

void Regime::record(Condition condition)
{
    if (has_reached(condition))
        return;

    reached_conditions_ |= condition;
    snapshots_[condition] = phases_.last_data();

    if (save_lattice_ and not root_.empty())
        write<xyz>(
            root_ / "lattice" / magic_enum::enum_name(condition),
            phases_.microstate().to_xyz_file(false));
}

