#include "pch.h"

#include "regime.h"
#include <cassert>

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
    text += std::format("save_lattice = {}\nsave_pore_history = {}\n", save_lattice_, save_pore_history_);

    return text;
}

void Regime::initialize(Simulation const& kmc)
{
    simulation_ = &kmc;
    auto const& crystal{ kmc.microstate() };
    reached_conditions_ = {};
    snapshots_ = {};
    history_.clear();

    site_count_ = crystal.size();
    neighbor_cutoff_ = crystal.geometry().neighbor_cutoff();
    lattice_volume_ = crystal.geometry().shape().volume();
    pristine_.assign(site_count_, false);
    pore_sites_ = pristine_sites_ = broken_bonds_ = total_degree_ = solid_degree_ = 0;
    surface_sites_.reset();
    if (((marker_conditions_ | stop_conditions_) & Condition::passivated) != Condition::none)
        surface_sites_ = 0;
    Count gold{};
    for (auto site : crystal.sites())
    {
        const auto degree{ site.max_neighbors() };
        total_degree_ += degree;
        if (site.is_vacant())
        {
            ++pore_sites_;
            continue;
        }
        pristine_[site.index()] = true;
        ++pristine_sites_;
        gold += site.element() == chemistry::Element::Au;
        solid_degree_ += degree;
        const auto vacancies{ degree - site.coordination() };
        broken_bonds_ += vacancies;
        if (surface_sites_)
            *surface_sites_ += vacancies != 0;
    }

    const double x0{ site_count_ == 0 ? 0.0 : static_cast<double>(gold) / site_count_ };
    passivation_factor_.reset();
    if (x0 < 1.0)
        passivation_factor_ = x0 / (1.0 - x0);
    max_surface_excess_ = std::numeric_limits<double>::lowest();
    last_snapshot_ = kmc::Snapshot::capture(kmc);
    pore_length_ = solid_length_ = {};

    populations_ = {};
    interval_start_ = kmc.time();
    dissolution_integral_ = {};
    dissolution_flux_.reset();
    maximum_dissolution_flux_ = {};
    if (detects_arrest())
    {
        auto const& counts{ kmc.class_counts() };
        for (std::size_t key{ 1 }; key < populations_.size(); ++key)
            if (kmc.kinetics().descriptor(static_cast<kmc::RateClassKey>(key)).event == Event::dissolution)
                populations_[key] = { counts[key], interval_start_, true };
    }

    if (save_pore_history_ and not root_.empty())
        write<csv>(root_ / "phases",
            "key:step,time/s,pore_fraction,pore_correlation_length/nm\n");
}

template <bool insert>
void Regime::update_occupation(lattice::Index index)
{
    auto const& crystal{ simulation_->microstate() };
    const auto site{ crystal.site(index) };
    assert(site.is_occupied());
    const auto coordination{ site.coordination() };
    const auto degree{ site.max_neighbors() };
    const auto vacancies{ degree - coordination };

    if constexpr (insert)
    {
        --pore_sites_;
        solid_degree_ += degree;
        broken_bonds_ += vacancies;
        broken_bonds_ -= coordination;
    }
    else
    {
        ++pore_sites_;
        solid_degree_ -= degree;
        broken_bonds_ += coordination;
        broken_bonds_ -= vacancies;
        if (pristine_[index])
        {
            pristine_[index] = false;
            --pristine_sites_;
        }
    }

    // Surface-site populations are required only for passivation. Common
    // neighbors of a diffusion event pass through the same empty reference.
    if (surface_sites_)
    {
        Count bulk_neighbors{};
        if (coordination != 0)
            for (auto neighbor : crystal.neighbors(site))
                bulk_neighbors += neighbor.is_occupied() and neighbor.is_bulk();
        if constexpr (insert)
        {
            *surface_sites_ += vacancies != 0;
            *surface_sites_ -= bulk_neighbors;
        }
        else
        {
            *surface_sites_ += bulk_neighbors;
            *surface_sites_ -= vacancies != 0;
        }
    }
}

void Regime::observe_selected(kmc::event::Record const& record)
{
    if (record.outcome != kmc::event::Outcome::accepted)
        return;
    const auto source{ record.location().source() };
    if (simulation_->microstate().site(source).is_occupied())
        update_occupation<false>(source);
}

void Regime::observe_processed(kmc::event::Record const& record)
{
    if (record.sites().size() == 2)
        update_occupation<true>(record.sites()[1]);

    if (detects_arrest())
    {
        const auto time{ simulation_->time() };
        auto const& counts{ simulation_->class_counts() };
        for (auto key : simulation_->changed_class_keys())
            if (populations_[key].dissolution)
            {
                integrate_dissolution(key, time);
                populations_[key].count = counts[key];
            }
    }
}

void Regime::integrate_dissolution(kmc::RateClassKey key, kmc::Time time)
{
    auto& population{ populations_[key] };
    if (population.count != 0)
        dissolution_integral_ += population.count *
            simulation_->kinetics().kinetic_classes()[key].rate * (time - population.last_change);
    population.last_change = time;
}

void Regime::update_dissolution_flux(kmc::Time time)
{
    dissolution_flux_.reset();
    const auto elapsed{ time - interval_start_ };
    if (elapsed <= physics::quantity::TimeDifference{})
        return;
    for (std::size_t key{ 1 }; key < populations_.size(); ++key)
        if (populations_[key].dissolution)
            integrate_dissolution(static_cast<kmc::RateClassKey>(key), time);
    dissolution_flux_ = (dissolution_integral_ / elapsed).as<kmc::Rate>();
    maximum_dissolution_flux_ = std::max(maximum_dissolution_flux_, *dissolution_flux_);
    dissolution_integral_ = {};
    interval_start_ = time;
}

std::optional<double> Regime::relative_dissolution_flux() const
{
    if (not dissolution_flux_ or maximum_dissolution_flux_ <= kmc::Rate{})
        return std::nullopt;
    return (*dissolution_flux_ / maximum_dissolution_flux_).value();
}

Fraction Regime::pore_fraction() const
{
    return site_count_ == 0 ? Fraction{} : Fraction{ static_cast<double>(pore_sites_) / site_count_ };
}

Fraction Regime::pristine_fraction() const
{
    return site_count_ == 0 ? Fraction{} : Fraction{ static_cast<double>(pristine_sites_) / site_count_ };
}

Length Regime::correlation_length(Count population, Count correlation) const
{
    if (population == 0)
        return {};
    // The correlation length uses nominal coordination, including at open boundaries.
    const Fraction autocorrelation{static_cast<double>(correlation) /
        (Phases::max_coordination * population)};
    return neighbor_cutoff_ / physics::complement(autocorrelation);
}

Length Regime::pore_length() const { return pore_length_; }
Length Regime::solid_length() const { return solid_length_; }

Phases::Data Regime::capture_phases(Simulation const& kmc) const
{
    // Silver and pristine pair correlations are needed only in regime rows.
    // Their reconstruction does not require maintaining hot-path counters.
    Count silver_sites{}, silver_pairs{}, pristine_pairs{};
    auto const& crystal{ kmc.microstate() };
    for (auto site : crystal.sites())
    {
        const bool silver_site{ site.element() == chemistry::Element::Ag };
        const bool pristine_site{ pristine_[site.index()] };
        silver_sites += silver_site;
        if (not silver_site and not pristine_site)
            continue;
        for (auto neighbor : crystal.geometry().neighbors(site.index()))
        {
            if (silver_site)
                silver_pairs += crystal.element(neighbor) == chemistry::Element::Ag;
            if (pristine_site)
                pristine_pairs += pristine_[neighbor];
        }
    }

    Phases::Data data{ kmc::Snapshot::capture(kmc) };
    data.fractions[pore] = pore_fraction();
    data.fractions[solid] = Fraction{ static_cast<double>(site_count_ - pore_sites_) / site_count_ };
    data.fractions[pristine] = pristine_fraction();
    data.fractions[silver] = Fraction{ static_cast<double>(silver_sites) / site_count_ };
    data.correlation_lengths[pore] = pore_length_;
    data.correlation_lengths[solid] = solid_length_;
    data.correlation_lengths[pristine] = correlation_length(pristine_sites_, pristine_pairs);
    data.correlation_lengths[silver] = correlation_length(silver_sites, silver_pairs);
    return data;
}

void Regime::describe(simulation::Observables& out) const
{
    const auto conditions{ magic_enum::enum_flags_name(reached_conditions_) };
    out.scalar("Dealloying regime", conditions.empty() ? "None" : conditions);
    auto& fractions{out.history("Regime phase fractions", "Fraction")};
    fractions.curves.push_back({"Pore", {}, {pore_fraction().value()}});
    fractions.curves.push_back({"Pristine", {}, {pristine_fraction().value()}});
    auto& lengths{out.history("Regime correlation lengths", "Correlation length", "nm")};
    lengths.curves.push_back({"Pore", {}, {pore_length_.value() / 1e-9}});
    lengths.curves.push_back({"Solid", {}, {solid_length_.value() / 1e-9}});
    out.series("Broken bonds", "", static_cast<double>(broken_bonds_));
    if (surface_sites_) out.series("Surface sites", "", static_cast<double>(*surface_sites_));
    if (dissolution_flux_) out.series("Dissolution flux", "Hz", dissolution_flux_->value());
    if (const auto relative{ relative_dissolution_flux() })
        out.series("Relative dissolution flux", "", *relative);
}

auto Regime::lookback_start_step(Condition condition) const
{
    auto const fraction{ lookback_periods_.at(condition).value().value() };

    return (1.0 - fraction) * last_snapshot_.step;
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
    pore_length_ = correlation_length(pore_sites_, total_degree_ - solid_degree_ - broken_bonds_);
    solid_length_ = correlation_length(site_count_ - pore_sites_, solid_degree_ - broken_bonds_);
    if (detects_arrest())
        update_dissolution_flux(kmc.time());

    if (save_pore_history_ and not root_.empty())
        append<csv>(root_ / "phases", std::format("{},{:v:},{},{:v:nm}\n",
            kmc.step(), kmc.time(), pore_fraction(), pore_length_));

    auto const pore_volume{ lattice_volume_ * pore_fraction() };
    const auto radius_to_length{ sphere::radius(pore_volume) / pore_length_ };
    const auto surface_excess{ radius_to_length * 4. / 3. - 1.0 };
    if (surface_excess > max_surface_excess_)
        max_surface_excess_ = surface_excess.value();

    update_conditions(kmc, radius_to_length.value());
    update_history();
}

void Regime::update_conditions(Simulation const& kmc, double radius_to_length)
{
    std::optional<Phases::Data> data;
    for (auto condition : magic_enum::enum_values<Condition>())
        if ((marker_conditions_ & condition) != Condition::none and
            not has_reached(condition) and meets(condition, radius_to_length))
        {
            if (not data)
                data = capture_phases(kmc);
            record(condition, *data);
        }
}

void Regime::update_history()
{
    std::optional<Fraction> max_lookback;
    for (auto const& period : lookback_periods_)
        if (period and (not max_lookback or *period > *max_lookback))
            max_lookback = period;

    if (not max_lookback)
        return;

    history_.push_back({ last_snapshot_.step, solid_length_ });

    while (history_.front().step < physics::complement(*max_lookback).value() * history_.back().step)
        history_.pop_front();
}

void Regime::finalize(Simulation const& kmc)
{
    // Rejected selections may advance the clock after the last snapshot.
    if (not has_reached(stop_conditions_) and not snapshots_[Condition::none])
        snapshots_[Condition::none] = capture_phases(kmc);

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

    auto const current_length{ solid_length_ };

    return std::ranges::all_of(
        lookback(Condition::coarsening),
        [current_length](HistoryEntry const& previous) {
            return current_length >= previous.solid_length;
        });
}

bool Regime::is_passivated() const
{
    if (not passivation_factor_ or not surface_sites_ or *surface_sites_ == 0)
        return false;

    auto const passivation_fraction{ *passivation_factor_ *
        static_cast<double>(pore_sites_) / static_cast<double>(*surface_sites_) };

    return passivation_fraction >= thresholds_.at(Condition::passivated).value();
}

bool Regime::is_arrested() const
{
    if (auto relative{ relative_dissolution_flux() })
        return *relative < thresholds_.at(Condition::arrested).value();

    return false;
}

void Regime::record(Condition condition, Phases::Data const& data)
{
    if (has_reached(condition))
        return;

    reached_conditions_ |= condition;
    snapshots_[condition] = data;

    if (save_lattice_ and not root_.empty())
        write<xyz>(
            root_ / "lattice" / magic_enum::enum_name(condition),
            simulation_->microstate().to_xyz_file(false));
}

