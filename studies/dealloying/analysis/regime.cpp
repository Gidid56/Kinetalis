#include "pch.h"

#include "regime.h"
#include <algorithm>
#include <cassert>
#include <stdexcept>

#include "kmc/simulation.h"
#include "physics/equations/geometry.h"
#include "utility/file.h"

using physics::Fraction;

using namespace utility::file;
using enum utility::file::Type;

using namespace study::dealloying;
using namespace study::dealloying::analysis;
using namespace physics::equation;
using enum Phases::Phase;

Regime::Regime(std::filesystem::path const& root)
    : phases_{ root }, root_{ root }
{
    surface_.set_count_sites(false);
    event_flux_.set(Event::dissolution);
}

Regime& Regime::set_save_detailed_history(bool enabled)
{
    save_detailed_history_ = enabled;
    surface_.set_root_path(enabled ? root_ : std::filesystem::path{});
    event_flux_.set_root_path(enabled ? root_ : std::filesystem::path{});
    event_flux_.set(enabled ? Event::none : Event::dissolution);
    return *this;
}

std::string Regime::settings() const
{
    auto text{ std::format(
        "stop_conditions = {}\n"
        "marker_conditions = {}\n",
        magic_enum::enum_flags_name(stop_conditions_),
        magic_enum::enum_flags_name(marker_conditions_)) };

    auto append_parameters = [&](std::string_view name, auto const& parameters) {
        std::string entries;
        for (auto condition : magic_enum::enum_values<Condition>())
            if (auto const& value{ parameters[condition] })
                std::format_to(std::back_inserter(entries), "  {} = {}\n", condition, *value);

        if (not entries.empty())
            text += std::format("{}:\n{}", name, entries);
    };

    append_parameters("thresholds", thresholds_);
    append_parameters("lookback_periods", lookback_periods_);
    text += std::format("save_lattice = {}\nsave_pore_history = {}\nsave_detailed_history = {}\n",
        save_lattice_, save_pore_history_, save_detailed_history_);

    return text;
}

void Regime::initialize(Simulation const& kmc)
{
    simulation_ = &kmc;
    auto const& crystal{ kmc.microstate() };
    reached_conditions_ = {};
    snapshots_ = {};
    history_.clear();

    using History = Phases::History;
    if (save_detailed_history_)
    {
        phases_.set_incremental_correlations({ pore, solid, pristine, silver });
        phases_.set(History::full);
    }
    else
    {
        phases_.set_incremental_correlations({ pore, solid });
        phases_.set(save_pore_history_ ? History::pore : History::none);
    }
    surface_.set_count_sites(save_detailed_history_ or
        ((marker_conditions_ | stop_conditions_) & Condition::passivated) != Condition::none);

    lattice_volume_ = crystal.geometry().shape().volume();
    phases_.reset(kmc);
    surface_.reset(kmc);

    Count gold{};
    for (auto site : crystal.sites())
    {
        const auto coordination{ site.coordination() };
        const auto vacancies{ site.max_neighbors() - coordination };
        phases_.accumulate(site, coordination, vacancies);
        if (site.is_occupied())
        {
            gold += site.element() == chemistry::Element::Au;
            surface_.accumulate(vacancies);
        }
    }
    phases_.finish_initialization();
    surface_.finish_initialization();

    const double x0{ crystal.size() == 0 ? 0.0 : static_cast<double>(gold) / crystal.size() };
    passivation_factor_.reset();
    if (x0 < 1.0)
        passivation_factor_ = x0 / (1.0 - x0);
    max_surface_excess_ = std::numeric_limits<double>::lowest();
    last_snapshot_ = kmc::Snapshot::capture(kmc);

    if (measures_flux())
        event_flux_.initialize(kmc);
}

void Regime::observe_selected(kmc::event::Record const& record)
{
    if (record.outcome != kmc::event::Outcome::accepted)
        return;

    const auto site{ simulation_->microstate().site(record.location().source()) };
    if (site.is_occupied())
    {
        const auto coordination{ site.coordination() };
        const auto vacancies{ site.max_neighbors() - coordination };
        if (save_detailed_history_)
            phases_.remove<true, true>(site, coordination, vacancies);
        else
            phases_.remove<false, false>(site, coordination, vacancies);
        surface_.remove(site, coordination, vacancies);
    }
}

void Regime::observe_processed(kmc::event::Record const& record)
{
    if (record.sites().size() == 2)
    {
        const auto site{ simulation_->microstate().site(record.sites()[1]) };
        const auto coordination{ site.coordination() };
        const auto vacancies{ site.max_neighbors() - coordination };
        if (save_detailed_history_)
            phases_.insert<true>(site, coordination, vacancies);
        else
            phases_.insert<false>(site, coordination, vacancies);
        surface_.insert(site, coordination, vacancies);
    }

    if (save_detailed_history_)
        event_flux_.update<Event::none>();
    else if (detects_arrest() and not arrest_flux_)
        event_flux_.update<Event::dissolution>();
}

std::optional<double> Regime::relative_dissolution_flux() const
{
    return arrest_event_flux().relative_flux(Event::dissolution);
}

Fraction Regime::pore_fraction() const { return phases_.fraction(pore); }
Fraction Regime::pristine_fraction() const { return phases_.fraction(pristine); }
Length Regime::pore_length() const { return phases_.last_data().correlation_lengths[pore]; }
Length Regime::solid_length() const { return phases_.last_data().correlation_lengths[solid]; }

void Regime::describe(simulation::Observables& out) const
{
    const auto conditions{ magic_enum::enum_flags_name(reached_conditions_) };
    out.scalar("Dealloying regime", conditions.empty() ? "None" : conditions);
    auto& fractions{out.history("Regime phase fractions", "Fraction")};
    fractions.curves.push_back({"Pore", {}, {pore_fraction().value()}});
    fractions.curves.push_back({"Pristine", {}, {pristine_fraction().value()}});
    auto& lengths{out.history("Regime correlation lengths", "Correlation length", "nm")};
    lengths.curves.push_back({"Pore", {}, {pore_length().value() / 1e-9}});
    lengths.curves.push_back({"Solid", {}, {solid_length().value() / 1e-9}});
    out.series("Broken bonds", "", static_cast<double>(broken_bonds()));
    if (auto sites{ surface_sites() }) out.series("Surface sites", "", static_cast<double>(*sites));
    if (auto flux{ dissolution_flux() })
        out.series("Dissolution flux", "Hz", flux->value());
    if (const auto relative{ relative_dissolution_flux() })
        out.series("Relative dissolution flux", "", *relative);
    if (save_detailed_history_)
    {
        phases_.describe(out);
        event_flux_.describe(out);
    }
}

auto Regime::lookback_start_step(Condition condition) const
{
    return physics::complement(lookback_periods_.at(condition).value()).value() * last_snapshot_.step;
}

bool Regime::has_lookback(Condition condition) const
{
    return not history_.empty() and history_.front().step <= lookback_start_step(condition);
}

auto Regime::lookback(Condition condition) const
{
    auto const first_step{ lookback_start_step(condition) };

    return history_ | std::views::drop_while([first_step](HistoryEntry const& data) {
        return data.step < first_step;
    });
}

void Regime::snapshot(Simulation const& kmc)
{
    last_snapshot_ = kmc::Snapshot::capture(kmc);
    phases_.snapshot(kmc);
    surface_.snapshot(kmc);
    if (measures_flux())
        event_flux_.snapshot(kmc);

    auto const pore_volume{ lattice_volume_ * pore_fraction() };
    const auto radius_to_length{ sphere::radius(pore_volume) / pore_length() };
    const auto surface_excess{ radius_to_length * 4. / 3. - 1.0 };
    max_surface_excess_ = std::max(max_surface_excess_, surface_excess.value());

    update_conditions(kmc, radius_to_length.value());
    update_history();
}

void Regime::update_conditions(Simulation const& kmc, double radius_to_length)
{
    std::optional<Phases::Data> data;
    for (auto condition : magic_enum::enum_values<Condition>())
        if ((marker_conditions_ & condition) != Condition::none and
            (condition != Condition::arrested or not arrest_flux_) and
            not has_reached(condition) and meets(condition, radius_to_length))
        {
            if (not data)
                data = save_detailed_history_ ? phases_.last_data() : phases_.capture(kmc);
            record(condition, *data);
        }
}

void Regime::update_history()
{
    const auto max_lookback{ std::ranges::max(lookback_periods_) };

    if (not max_lookback)
        return;

    history_.push_back({ last_snapshot_.step, solid_length() });

    while (history_.front().step < physics::complement(*max_lookback).value() * history_.back().step)
        history_.pop_front();
}

void Regime::finalize(Simulation const& kmc)
{
    phases_.finalize(kmc);
    surface_.finalize(kmc);
    if (measures_flux())
        event_flux_.finalize(kmc);

    // Rejected selections may advance the clock after the last snapshot.
    if (not has_reached(stop_conditions_) and not snapshots_[Condition::none])
        snapshots_[Condition::none] = phases_.capture(kmc);

    if (root_.empty())
        return;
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
            condition,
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

    write<csv>(root_ / "surface_excess",
        std::format("key:condition,excess\nfinal,{}", max_surface_excess_));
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
    return pristine_fraction() < thresholds_.at(Condition::porous).value();
}

bool Regime::is_coarsening() const
{
    if (not has_reached(Condition::porous) or not has_lookback(Condition::coarsening))
        return false;

    auto const current_length{ solid_length() };

    return std::ranges::all_of(
        lookback(Condition::coarsening),
        [current_length](HistoryEntry const& previous) {
            return current_length >= previous.solid_length;
        });
}

bool Regime::is_passivated() const
{
    const auto sites{ surface_sites() };
    if (not passivation_factor_ or not sites or *sites == 0)
        return false;

    auto const passivation_fraction{ *passivation_factor_ *
        static_cast<double>(pore_sites()) / static_cast<double>(*sites) };

    return passivation_fraction >= thresholds_.at(Condition::passivated).value();
}

bool Regime::is_arrested() const
{
    const auto relative{ relative_dissolution_flux() };
    return relative and *relative < thresholds_.at(Condition::arrested).value();
}

void Regime::record(Condition condition, Phases::Data const& data)
{
    assert(not has_reached(condition));
    reached_conditions_ |= condition;
    snapshots_[condition] = data;

    if (save_lattice_ and not root_.empty())
        write<xyz>(
            root_ / "lattice" / magic_enum::enum_name(condition),
            simulation_->microstate().to_xyz_file(false));
}


// A full fixed-step block is the only observation eligible to update the
// historical peak or trigger an arrest. The mandatory initial and terminal
// snapshots may represent empty or incomplete blocks.
Regime::ArrestFlux::ArrestFlux(Regime& regime) : regime_{ regime }
{
    if (regime_.arrest_flux_)
        throw std::invalid_argument{ "Regime already has an independent arrest flux observer." };
    set(Event::dissolution);
    regime_.arrest_flux_ = this;
}

void Regime::ArrestFlux::initialize(Simulation const& kmc)
{
    if (resolution().snapshot_scale_factor != 1.0)
        throw std::invalid_argument{ "Arrest flux requires a fixed step resolution." };
    window_start_ = kmc.step();
    EventFlux::initialize(kmc);
}

void Regime::ArrestFlux::snapshot(Simulation const& kmc)
{
    const auto step{ kmc.step() };
    if (step - window_start_ != resolution().min_snapshot_step)
        return;

    EventFlux::snapshot(kmc);
    window_start_ = step;
    if (regime_.detects_arrest() and not regime_.has_reached(Condition::arrested)
        and regime_.is_arrested())
        regime_.record(Condition::arrested, regime_.phases_.capture(kmc));
}
