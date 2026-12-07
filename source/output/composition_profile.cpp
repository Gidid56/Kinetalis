#include "pch.h"
#include "composition_profile.h"
#include "kmc/simulation.h"
#include "utility/file.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <format>
#include <iterator>
#include <set>
#include <stdexcept>

using namespace output;
using enum utility::file::Type;

CompositionProfile::CompositionProfile(std::filesystem::path const& root, math::Axis axis)
    : Writer{ root }, axis_{ axis }
{
    if (axis != math::Axis::x and axis != math::Axis::y and axis != math::Axis::z)
        throw std::invalid_argument{ "Composition profile requires a Cartesian axis." };
}

std::size_t CompositionProfile::element_index(Element element)
{
    if (element == Element::none)
        return active_elements.size();

    auto const it{ std::ranges::find(active_elements, element) };
    if (it == active_elements.end())
        throw std::invalid_argument{ "Composition profile encountered an inactive element." };
    return static_cast<std::size_t>(it - active_elements.begin());
}

std::size_t CompositionProfile::Layer::count(Element element) const
{
    return populations[element_index(element)];
}

void CompositionProfile::capture_init(kmc::Simulation const& simulation)
{
    layers_.clear();
    pending_count_ = 0;
    origin_ = inverse_spacing_ = 0;
    direct_ = false;

    constexpr auto tolerance{ lattice::epsilon::distance.value() };
    std::set<double> positions;
    for (auto const& site : simulation.lattice().sites())
    {
        const double z{ site.position()[axis_].value() };
        physics::validate_value<physics::Domain::unrestricted,
            physics::NumericalRange::finite, std::invalid_argument>(
            z, "Nonfinite composition-profile coordinate.");
        const auto upper{ positions.lower_bound(z) };
        if (upper != positions.end() and std::abs(*upper - z) <= tolerance)
            continue;
        if (upper != positions.begin() and std::abs(*std::prev(upper) - z) <= tolerance)
            continue;
        positions.emplace_hint(upper, z);
    }

    if (positions.empty())
        return;

    layers_.reserve(positions.size());
    for (double z : positions)
        layers_.push_back({ lattice::Displacement{ z } });

    origin_ = *positions.begin();
    direct_ = layers_.size() == 1;
    if (layers_.size() > 1)
    {
        const double spacing{ (*positions.rbegin() - origin_) / (layers_.size() - 1) };
        if (spacing > 4 * tolerance)
        {
            direct_ = true;
            for (std::size_t i{}; i < layers_.size(); ++i)
                if (std::abs(layers_[i].position.value() - (origin_ + i * spacing)) > tolerance)
                {
                    direct_ = false;
                    break;
                }
            if (direct_)
                inverse_spacing_ = 1 / spacing;
        }
    }

    // Assign against the final plane positions, not the order of discovery.
    for (auto const& site : simulation.lattice().sites())
    {
        auto& layer{ layers_[layer_index(site.position()[axis_].value())] };
        ++layer.site_count;
        ++layer.populations[element_index(site.element())];
    }
}

std::size_t CompositionProfile::layer_index(double coordinate) const
{
    assert(not layers_.empty());
    if (direct_)
    {
        if (layers_.size() == 1)
            return 0;
        const auto index{ static_cast<std::size_t>(
            (coordinate - origin_) * inverse_spacing_ + 0.5) };
        assert(index < layers_.size());
        return index;
    }

    auto const upper{ std::lower_bound(layers_.begin(), layers_.end(), coordinate,
        [](Layer const& layer, double z) { return layer.position.value() < z; }) };
    if (upper == layers_.begin())
        return 0;
    if (upper == layers_.end())
        return layers_.size() - 1;
    const auto lower{ std::prev(upper) };
    const auto closest{ coordinate - lower->position.value() <= upper->position.value() - coordinate
        ? lower : upper };
    return static_cast<std::size_t>(closest - layers_.begin());
}

void CompositionProfile::observe_selected(kmc::event::Record const& record)
{
    pending_count_ = 0;
    if (record.outcome != kmc::event::Outcome::accepted)
        return;

    for (auto const* site : record.sites())
        pending_[pending_count_++] = { layer_index(site->position()[axis_].value()), site->element() };

    // A diffusion hop within one plane only exchanges its occupancies.
    if (record.type == kmc::event::Type::diffusion and pending_count_ == 2 and
        pending_[0].layer == pending_[1].layer)
        pending_count_ = 0;
}

void CompositionProfile::observe_processed(kmc::event::Record const& record)
{
    if (record.outcome != kmc::event::Outcome::accepted)
        return;

    for (std::size_t i{}; i < pending_count_; ++i)
    {
        auto const element{ record.sites()[i]->element() };
        auto const before{ pending_[i] };
        if (element == before.element)
            continue;
        auto& populations{ layers_[before.layer].populations };
        auto& previous{ populations[element_index(before.element)] };
        assert(previous > 0);
        --previous;
        ++populations[element_index(element)];
    }
    pending_count_ = 0;
}

std::string CompositionProfile::settings() const
{
    return std::format("axis = {}\n", enum_flags_name(axis_));
}

void CompositionProfile::write_init(kmc::Simulation const&)
{
    std::string header{ "key:step,key:layer,z/nm,time/s,vacancy_fraction" };
    for (auto element : active_elements)
        std::format_to(std::back_inserter(header), ",{}_fraction", element);
    utility::file::write<csv>(writer_path(), header += '\n');
}

void CompositionProfile::write_snapshot(kmc::Simulation const& simulation)
{
    std::string rows;
    for (std::size_t i{}; i < layers_.size(); ++i)
    {
        auto const& layer{ layers_[i] };
        std::format_to(std::back_inserter(rows), "{},{},{:v:nm},{:v:},{}",
            simulation.step(), i, layer.position, simulation.time(), layer.fraction(Element::none));
        for (auto element : active_elements)
            std::format_to(std::back_inserter(rows), ",{}", layer.fraction(element));
        rows += '\n';
    }
    utility::file::append<csv>(writer_path(), rows);
}
