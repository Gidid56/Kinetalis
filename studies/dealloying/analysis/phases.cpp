#include "pch.h"

#include "phases.h"
#include <cassert>
#include <stdexcept>

#include "utility/file.h"

using namespace utility;
using enum file::Type;
using namespace study::dealloying::analysis;
using enum Phases::Phase;

Phases& Phases::set_incremental_correlations(std::initializer_list<Phase> phases)
{
    if (std::ranges::find(phases, pore) == phases.end() or
        std::ranges::find(phases, solid) == phases.end())
        throw std::invalid_argument{ "Pore and solid correlations are always incremental." };
    incremental_pristine_ = std::ranges::find(phases, pristine) != phases.end();
    incremental_silver_ = std::ranges::find(phases, silver) != phases.end();
    return *this;
}

bool Phases::is_phase(Site const& site, Phase phase) const
{
    switch (phase)
    {
        case pore: return site.is_vacant();
        case solid: return site.is_occupied();
        case pristine: return pristine_[site.index()];
        case silver: return site.element() == chemistry::Element::Ag;
    }
    return false;
}

void Phases::reset(Simulation const& simulation)
{
    crystal_ = &simulation.microstate();
    neighbor_cutoff_ = crystal_->geometry().neighbor_cutoff();
    site_count_ = crystal_->size();
    pristine_.assign(site_count_, false);
    counts_ = {};
    correlation_ = {};
    last_data_ = {};
}

void Phases::finish_initialization()
{
    // All initially occupied sites are pristine.
    if (incremental_pristine_)
        correlation_[pristine] = correlation_[solid];

    if (root_.empty() or history_ == History::none)
        return;

    std::string header{ "key:step,time/s" };
    for (auto phase : active_phases)
        if (history_ == History::full or phase == pore)
            std::format_to(std::back_inserter(header),
                ",{0}_fraction,{0}_correlation_length/nm", phase);

    file::write<csv>(root_ / name(), header += '\n');
}

void Phases::initialize(Simulation const& simulation)
{
    reset(simulation);
    for (auto site : crystal_->sites())
    {
        const auto coordination{ site.coordination() };
        accumulate(site, coordination, site.max_neighbors() - coordination);
    }
    finish_initialization();
}

void Phases::remove_correlations(Site const& site, bool count_pristine, bool count_silver)
{
    if (count_pristine)
    {
        Count pristine_neighbors{}, silver_neighbors{};
        for (auto neighbor : site.neighbors())
        {
            pristine_neighbors += pristine_[neighbor];
            if (count_silver)
                silver_neighbors += crystal_->element(neighbor) == chemistry::Element::Ag;
        }
        correlation_[pristine] -= 2 * pristine_neighbors;
        if (count_silver)
            correlation_[silver] -= 2 * silver_neighbors;
    }
    else if (count_silver)
        correlation_[silver] -= 2 * site.coordination(chemistry::Element::Ag);

    if (count_silver)
        --counts_[silver];
}

void Phases::add_silver(Site const& site, Count pair_factor)
{
    ++counts_[silver];
    correlation_[silver] += pair_factor * site.coordination(chemistry::Element::Ag);
}

void Phases::observe_selected(kmc::event::Record const& record)
{
    if (record.outcome != kmc::event::Outcome::accepted)
        return;
    const auto site{ crystal_->site(record.location().source()) };
    if (site.is_occupied())
    {
        const auto coordination{ site.coordination() };
        remove(site, coordination, site.max_neighbors() - coordination);
    }
}

void Phases::observe_processed(kmc::event::Record const& record)
{
    if (record.sites().size() == 2)
    {
        const auto site{ crystal_->site(record.sites()[1]) };
        const auto coordination{ site.coordination() };
        insert(site, coordination, site.max_neighbors() - coordination);
    }
}

void Phases::reconstruct(Counts& counts, Counts& correlations) const
{
    if (incremental_pristine_ and incremental_silver_)
        return;

    // Evaluate only the missing measurements, resolving each required
    // neighborhood at most once. No hot-path counters are needed for them.
    for (auto site : crystal_->sites())
    {
        const bool silver_site{ not incremental_silver_ and
            site.element() == chemistry::Element::Ag };
        const bool pristine_site{ not incremental_pristine_ and pristine_[site.index()] };
        counts[silver] += silver_site;
        if (not silver_site and not pristine_site)
            continue;
        for (auto neighbor : site.neighbors())
        {
            if (silver_site)
                correlations[silver] += crystal_->element(neighbor) == chemistry::Element::Ag;
            if (pristine_site)
                correlations[pristine] += pristine_[neighbor];
        }
    }
}

Phases::Count Phases::count(Phase phase) const
{
    if (phase == solid)
        return site_count_ - counts_[pore];
    if (phase == silver and not incremental_silver_)
        return std::ranges::count(crystal_->sites(), chemistry::Element::Ag, &Site::element);
    return counts_[phase];
}

Phases::Count Phases::correlation_count(Phase phase) const
{
    if ((phase == pristine and not incremental_pristine_) or
        (phase == silver and not incremental_silver_))
    {
        auto counts{ counts_ }, correlations{ correlation_ };
        reconstruct(counts, correlations);
        return correlations[phase];
    }
    return correlation_[phase];
}

auto Phases::fraction(Count population) const -> Fraction
{
    return site_count_ == 0 ? Fraction{} : Fraction{ static_cast<double>(population) / site_count_ };
}

auto Phases::fraction(Phase phase) const -> Fraction { return fraction(count(phase)); }

auto Phases::correlation_length(Count population, Count correlation) const -> Length
{
    if (population == 0)
        return {};
    // Nominal coordination also applies at open boundaries.
    const Fraction autocorrelation{ static_cast<double>(correlation) /
        (max_coordination * population) };
    return neighbor_cutoff_ / physics::complement(autocorrelation);
}

auto Phases::correlation_length(Phase phase) const -> Length
{
    if ((phase == pristine and not incremental_pristine_) or
        (phase == silver and not incremental_silver_))
    {
        auto counts{ counts_ }, correlations{ correlation_ };
        reconstruct(counts, correlations);
        return correlation_length(counts[phase], correlations[phase]);
    }
    return correlation_length(count(phase), correlation_count(phase));
}

Phases::Data Phases::capture(Simulation const& simulation) const
{
    auto counts{ counts_ }, correlations{ correlation_ };
    counts[solid] = site_count_ - counts[pore];
    reconstruct(counts, correlations);

    Data data{ kmc::Snapshot::capture(simulation) };
    for (auto phase : active_phases)
    {
        data.fractions[phase] = fraction(counts[phase]);
        data.correlation_lengths[phase] = correlation_length(counts[phase], correlations[phase]);
    }
    return data;
}

void Phases::snapshot(Simulation const& simulation)
{
    if (history_ == History::full)
        last_data_ = capture(simulation);
    else
    {
        last_data_ = { kmc::Snapshot::capture(simulation) };
        last_data_.correlation_lengths[pore] = correlation_length(pore);
        last_data_.correlation_lengths[solid] = correlation_length(solid);
    }

    if (root_.empty() or history_ == History::none)
        return;
    std::string text{ std::format("{},{:.17g}", simulation.step(), simulation.time().value()) };
    if (history_ == History::pore)
        std::format_to(std::back_inserter(text), ",{},{:v:nm}", fraction(pore), last_data_.correlation_lengths[pore]);
    else
        for (auto phase : active_phases)
            std::format_to(std::back_inserter(text), ",{},{:v:nm}",
                last_data_.fractions[phase], last_data_.correlation_lengths[phase]);
    file::append<csv>(root_ / name(), text += '\n');
}

void Phases::describe(simulation::Observables& out) const
{
    // A compact snapshot must not trigger full reconstruction for display.
    auto& fractions{ out.history("Phase fractions", "Fraction") };
    for (auto phase : active_phases)
        if (history_ == History::full or phase != silver or incremental_silver_)
            fractions.curves.push_back({ std::string{ magic_enum::enum_name(phase) }, {},
                { (history_ == History::full ? last_data_.fractions[phase] : fraction(phase)).value() } });

    auto& lengths{ out.history("Phase correlation lengths", "Correlation length", "nm") };
    lengths.log_x = true;
    lengths.log_y = true;
    for (auto phase : active_phases)
        if (history_ == History::full or
            ((phase != pristine or incremental_pristine_) and (phase != silver or incremental_silver_)))
            lengths.curves.push_back({ std::string{ magic_enum::enum_name(phase) }, {},
                { (history_ == History::full or phase == pore or phase == solid ?
                    last_data_.correlation_lengths[phase] : correlation_length(phase)).value() / 1e-9 } });
}

std::string Phases::settings() const
{
    return std::format("max_coordination = {}\nincremental_pristine = {}\nincremental_silver = {}\nhistory = {}\n",
        max_coordination, incremental_pristine_, incremental_silver_, magic_enum::enum_name(history_));
}
