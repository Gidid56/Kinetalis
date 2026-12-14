#include "pch.h"

#include "phases.h"
#include <cassert>

#include "kmc/simulation.h"
#include "utility/file.h"

using physics::Fraction;
using physics::quantity::Length;

using namespace utility;
using enum file::Type;

using namespace lattice;

using namespace studies::dealloying::analysis;

bool Phases::is_phase(Microstate::Site const& site, Phase phase) const
{
    switch (phase)
    {
        case Phase::pore: return site.is_vacant();
        case Phase::solid: return site.is_occupied();
        case Phase::pristine: return pristine_[site.index()];
        case Phase::silver: return site.element() == chemistry::Element::Ag;
    }
    return false;
}

void Phases::initialize(Simulation const& kmc)
{
    last_data_ = {};

    crystal_ = &kmc.microstate();
    neighbor_cutoff_ = crystal_->geometry().neighbor_cutoff();
    site_count_ = crystal_->sites().size();
    pristine_.assign(site_count_, false);

    counts_.fill(0);
    correlation_.fill(0);

    using enum Phase;
    for (auto site : crystal_->sites())
    {
        if (site.is_vacant())
        {
            ++counts_[pore];
            correlation_[pore] += site.vacant_neighbors();
        }
        else
        {
            pristine_[site.index()] = true;
            ++counts_[solid];
            correlation_[solid] += site.coordination();
            if (site.element() == chemistry::Element::Ag)
            {
                ++counts_[silver];
                correlation_[silver] += crystal_->coordination(site.index(), chemistry::Element::Ag);
            }
        }
    }
    // Initially every occupied site is pristine.
    counts_[pristine] = counts_[solid];
    correlation_[pristine] = correlation_[solid];

    if (root_.empty())
        return;
    std::string header{ "key:step,time/s" };

    for (auto phase : active_phases)
        std::format_to(
            std::back_inserter(header),
            ",{0}_fraction,{0}_correlation_length/nm",
            phase);

    file::write<csv>((root_ / name()), header += '\n');
}

void Phases::snapshot(Simulation const& kmc)
{
    last_data_ = { kmc.step(), kmc.time() };

    for (auto phase : active_phases)
    {
        last_data_.fractions[phase] = Fraction{ static_cast<double>(counts_[phase]) / site_count_ };
        last_data_.correlation_lengths[phase] = calculate_correlation_length(phase);
    }

    if (root_.empty())
        return;
    std::string text{ std::format("{},{:v:}", kmc.step(), kmc.time()) };

    for (auto phase : active_phases)
        std::format_to(
            std::back_inserter(text),
            ",{},{:v:nm}",
            fraction(phase),
            correlation_length(phase));

    file::append<csv>((root_ / name()), text += '\n');
}

void Phases::observe_selected(kmc::event::Record const& record)
{
    if (record.outcome != kmc::event::Outcome::accepted)
        return;

    using enum Phase;
    const auto sites{ record.sites() };
    const auto source{ crystal_->site(sites[0]) };
    const bool diffusion{ sites.size() == 2 };

    // Dissolution removes one occupation; diffusion exchanges an atom and
    // a vacancy. Remove their old directed bond contributions.
    if (diffusion)
    {
        const auto target{ crystal_->site(sites[1]) };
        assert(source.is_occupied() and target.is_vacant());
        correlation_[pore] -= 2 * target.vacant_neighbors();
    }
    else if (source.is_vacant())
    {
        // A no-op vacancy removal (if configured) changes no populations.
        correlation_[pore] -= 2 * source.vacant_neighbors();
        return;
    }
    else
    {
        ++counts_[pore];
        --counts_[solid];
        if (source.element() == chemistry::Element::Ag)
            --counts_[silver];
    }

    correlation_[solid] -= 2 * source.coordination();

    const bool was_pristine{ pristine_[source.index()] };
    const bool was_silver{ source.element() == chemistry::Element::Ag };
    if (was_pristine)
        --counts_[pristine];
    if (was_pristine and was_silver)
    {
        Count pristine_neighbors{}, silver_neighbors{};
        for (auto neighbor : crystal_->geometry().neighbors(source.index()))
        {
            pristine_neighbors += pristine_[neighbor];
            silver_neighbors += crystal_->element(neighbor) == chemistry::Element::Ag;
        }
        correlation_[pristine] -= 2 * pristine_neighbors;
        correlation_[silver] -= 2 * silver_neighbors;
    }
    else if (was_pristine)
    {
        Count neighbors{};
        for (auto neighbor : crystal_->geometry().neighbors(source.index()))
            neighbors += pristine_[neighbor];
        correlation_[pristine] -= 2 * neighbors;
    }
    else if (was_silver)
        correlation_[silver] -= 2 * crystal_->coordination(source.index(), chemistry::Element::Ag);
}

void Phases::observe_processed(kmc::event::Record const& record)
{
    using enum Phase;
    const auto sites{ record.sites() };
    const auto source{ crystal_->site(sites[0]) };
    assert(source.is_vacant());
    pristine_[sites[0]] = false;
    correlation_[pore] += 2 * source.vacant_neighbors();

    if (sites.size() == 2)
    {
        const auto target{ crystal_->site(sites[1]) };
        assert(target.is_occupied());
        pristine_[sites[1]] = false;
        correlation_[solid] += 2 * target.coordination();
        if (target.element() == chemistry::Element::Ag)
            correlation_[silver] += 2 * crystal_->coordination(target.index(), chemistry::Element::Ag);
    }
    // Pristine membership can only be lost. Diffusion preserves the other
    // phase populations, so no population or pristine updates are needed here.
}

std::string Phases::settings() const
{
    std::string text{ "active_phases = [" };
    bool first{ true };
    for (auto phase : active_phases)
    {
        if (not first)
            text += ", ";
        first = false;
        std::format_to(std::back_inserter(text), "{}", phase);
    }
    std::format_to(std::back_inserter(text), "]\nmax_coordination = {}\n", max_coordination);
    return text;
}

Length Phases::calculate_correlation_length(Phase phase)
{
    if (counts_[phase] == 0)
        return Length{};

    const Fraction auto_correlation{ static_cast<double>(correlation_[phase]) /
                                         (max_coordination * counts_[phase]) };
    return neighbor_cutoff_ / physics::complement(auto_correlation);
}

