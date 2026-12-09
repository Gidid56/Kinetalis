#include "pch.h"

#include "phases.h"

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
        case Phase::pristine: return site.is_occupied() and pristine_[site.index()];
        case Phase::silver: return site.element() == chemistry::Element::Ag;
    }
    return false;
}

void Phases::capture_init(kmc::Simulation const& kmc)
{
    last_data_ = {};

    crystal_ = &kmc::microstate_of<Microstate>(kmc);
    neighbor_cutoff_ = crystal_->geometry().neighbor_cutoff();
    outer_surface_area_ = crystal_->geometry().shape().surface_area();
    site_count_ = crystal_->sites().size();
    pristine_.assign(site_count_, true);

    counts_.fill(0);
    correlation_.fill(0);

    for (auto site : crystal_->sites())
        for (auto phase : active_phases)
            if (is_phase(site, phase))
            {
                ++counts_[phase];

                correlation_[phase] += phase_neighbor_count(site, phase);
            }
}

void Phases::capture_snapshot(kmc::Simulation const& kmc)
{
    last_data_ = { kmc.step(), kmc.time() };

    for (auto phase : active_phases)
    {
        last_data_.fractions[phase] = Fraction{ static_cast<double>(counts_[phase]) / site_count_ };
        last_data_.correlation_lengths[phase] = calculate_correlation_length(phase);
    }
}

Phases::Count Phases::phase_neighbor_count(Microstate::Site const& site, Phase phase) const
{
    if (phase == Phase::pore)
        return site.vacant_neighbors();
    if (phase == Phase::solid)
        return site.coordination();

    return std::ranges::count_if(crystal_->neighbors(site), [this, phase](auto neighbor) {
        return is_phase(neighbor, phase);
    });
}

void Phases::update(kmc::event::Record const& record, bool add)
{
    // Count each directed bond incident to the event location exactly once.
    for (auto index : record.sites())
    {
        auto site{ crystal_->site(index) };
        for (auto phase : active_phases)
        {
            if (not is_phase(site, phase))
                continue;
            // External bonds contribute in both directions. Internal bonds
            // also appear when the other event site is visited, so subtract
            // their multiplicity here. For ordinary diffusion the two
            // occupations are different and this correction is unnecessary.
            auto bonds{ 2 * phase_neighbor_count(site, phase) };
            for (auto other : record.sites())
                if (other != index and is_phase(crystal_->site(other), phase))
                    bonds -= std::ranges::count(crystal_->geometry().neighbors(index), other);

            if (add)
            {
                ++counts_[phase];
                correlation_[phase] += bonds;
            }
            else
            {
                --counts_[phase];
                correlation_[phase] -= bonds;
            }
        }
    }
}

void Phases::observe_selected(kmc::event::Record const& record)
{
    if (record.outcome != kmc::event::Outcome::accepted)
        return;

    for (std::size_t i{}; i < record.sites().size(); ++i)
        before_[i] = crystal_->element(record.sites()[i]);
    update(record, false);
}

void Phases::observe_processed(kmc::event::Record const& record)
{
    if (record.outcome != kmc::event::Outcome::accepted)
        return;

    for (std::size_t i{}; i < record.sites().size(); ++i)
    {
        const auto index{ record.sites()[i] };
        if (before_[i] != crystal_->element(index))
            pristine_[index] = false;
    }
    update(record, true);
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

void Phases::write_init(kmc::Simulation const&)
{
    std::string header{ default_header };

    for (auto phase : active_phases)
        std::format_to(
            std::back_inserter(header),
            ",{0}_fraction,{0}_correlation_length/nm",
            phase);

    file::write<csv>(writer_path(), header += '\n');
}

void Phases::write_snapshot(kmc::Simulation const& kmc)
{
    std::string text{ std::format("{},{:v:}", kmc.step(), kmc.time()) };

    for (auto phase : active_phases)
        std::format_to(
            std::back_inserter(text),
            ",{},{:v:nm}",
            fraction(phase),
            correlation_length(phase));

    file::append<csv>(writer_path(), text += '\n');
}

