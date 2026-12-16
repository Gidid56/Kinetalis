#pragma once
#include "kmc/observer.h"
#include "kmc/simulation.h"
#include "microstate/element/elements.h"
#include "utility/file.h"
#include <format>
#include <algorithm>
#include <cassert>
#include <set>
#include <stdexcept>
#include "utility/enums.h"
#include "lattice/types.h"
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace kmc::observer
{
    template <class Simulation_>
    class CompositionProfile : public kmc::Observer<Simulation_>
    {
    public:
        static constexpr auto geometry_storage{lattice::geometry::Storage::positions};
        void describe(simulation::Observables& out) const override
        {
            using namespace physics::unit::literals;
            auto& plot = out.profile("Composition profile", "Site fraction", "", magic_enum::enum_flags_name(axis_), "nm");
            auto add = [&](Element element, std::string label) {
                simulation::observable::Curve curve{std::move(label), {}, {}};
                for (auto const& layer : layers_)
                {
                    curve.x.push_back((layer.position - Position{}).value() / 1e-9);
                    curve.y.push_back(layer.fraction(element));
                }
                plot.curves.push_back(std::move(curve));
            };
            add(Element::none, "Vacancies");
            for (auto element : elements_)
                if (element != Element::none)
                    add(element, std::string{magic_enum::enum_name(element)});
        }
        using Microstate = typename Simulation_::Microstate;

        using Element = chemistry::Element;
        using Position = physics::quantity::Position;

        struct Layer
        {
            Position position{};
            std::size_t site_count{};
            enums::array<Element, std::size_t> populations{};

            std::size_t count(Element element) const { return populations[element]; }
            double fraction(Element element) const
            {
                return static_cast<double>(count(element)) / site_count;
            }
        };

        explicit CompositionProfile(std::filesystem::path const& root = {}) : root_{ root } {}

        auto& set_axis(math::Axis axis)
        {
            if (axis != math::Axis::x and axis != math::Axis::y and axis != math::Axis::z)
                throw std::invalid_argument{ "Composition profile requires a Cartesian axis." };
            axis_ = axis;
            return *this;
        }

        auto& set_elements(std::vector<Element> elements)
        {
            elements_ = std::move(elements);
            return *this;
        }

        auto const& layers() const noexcept { return layers_; }
        bool uses_direct_indexing() const noexcept { return direct_; }

        bool observes_selected() const override { return true; }
        bool observes_rejected_selection() const override { return false; }
        bool observes_processed() const override { return true; }

        void initialize(Simulation_ const& sim) override
        {
            crystal_ = &sim.microstate();
            initialize_layers();

            if (root_.empty()) return;
            auto header{ std::format("key:step,key:layer,{}/nm,time/s,vacancy_fraction",
                magic_enum::enum_flags_name(axis_)) };
            for (auto element : elements_)
                std::format_to(std::back_inserter(header), ",{}_fraction", element);
            utility::file::write<utility::file::Type::csv>((root_ / name()), header += '\n');
        }

        void observe_selected(kmc::event::Record const& record) override
        {
            if (record.outcome == kmc::event::Outcome::accepted)
            {
                for (auto index : record.sites())
                {
                    auto site{ crystal_->site(index) };
                    auto& count{ layers_[layer_index(site.position()[axis_])].populations[site.element()] };
                    assert(count > 0);
                    --count;
                }
            }
        }

        void observe_processed(kmc::event::Record const& record) override
        {
            for (auto index : record.sites())
            {
                auto site{ crystal_->site(index) };
                ++layers_[layer_index(site.position()[axis_])].populations[site.element()];
            }
        }

    private:
        std::string_view name() const override { return "composition_profile"; }
        std::string settings() const override
        {
            return std::format("axis = {}\n", magic_enum::enum_flags_name(axis_));
        }

        void snapshot(Simulation_ const& sim) override
        {
            if (root_.empty()) return;
            std::string rows;
            auto const& layers{ layers_ };
            for (std::size_t i{}; i < layers.size(); ++i)
            {
                auto const& layer{ layers[i] };
                std::format_to(std::back_inserter(rows), "{},{},{:v:nm},{:v:},{}",
                    sim.step(), i, layer.position, sim.time(), layer.fraction(Element::none));
                for (auto element : elements_)
                    std::format_to(std::back_inserter(rows), ",{}", layer.fraction(element));
                rows += '\n';
            }
            utility::file::append<utility::file::Type::csv>((root_ / name()), rows);
        }

        void initialize_layers()
        {
            layers_.clear();
            origin_ = {};
            inverse_spacing_ = {};
            direct_ = false;

            const auto& shape{ crystal_->geometry().shape() };
            const auto scale{ shape.parameters().max() + physics::abs(
                shape.center()[axis_] - Position{}) };
            const lattice::Distance tolerance{ scale * physics::Ratio{ 4 * math::default_relative_tolerance<double>() } };
            std::set<Position> positions;
            for (auto const& site : crystal_->sites())
            {
                const auto z{ site.position()[axis_] };
                z.validate();
                const auto upper{ positions.lower_bound(z) };
                if (upper != positions.end() and physics::abs(*upper - z) <= tolerance)
                    continue;
                if (upper != positions.begin() and physics::abs(*std::prev(upper) - z) <= tolerance)
                    continue;
                positions.emplace_hint(upper, z);
            }

            if (positions.empty())
                return;

            layers_.reserve(positions.size());
            for (auto z : positions)
                layers_.push_back({ z });

            origin_ = *positions.begin();
            direct_ = layers_.size() == 1;
            if (layers_.size() > 1)
            {
                const auto spacing{ (*positions.rbegin() - origin_) / (layers_.size() - 1) };
                if (spacing > 4u * tolerance)
                {
                    direct_ = true;
                    for (std::size_t i{}; i < layers_.size(); ++i)
                        if (physics::abs(layers_[i].position - (origin_ + i * spacing)) > tolerance)
                        {
                            direct_ = false;
                            break;
                        }
                    if (direct_)
                        inverse_spacing_ = 1 / spacing;
                }
            }

            // Assign against the final plane positions, not the order of discovery.
            enums::array<Element, bool> encountered{};
            for (auto const& site : crystal_->sites())
            {
                auto& layer{ layers_[layer_index(site.position()[axis_])] };
                ++layer.site_count;
                ++layer.populations[site.element()];
                encountered[site.element()] = true;
            }
            if (elements_.empty())
                for (auto element : magic_enum::enum_values<Element>())
                    if (element != Element::none and encountered[element])
                        elements_.push_back(element);

        }

        std::size_t layer_index(Position coordinate) const
        {
            assert(not layers_.empty());
            if (direct_)
            {
                if (layers_.size() == 1)
                    return 0;
                const auto index{ static_cast<std::size_t>(
                    ((coordinate - origin_) * inverse_spacing_ + 0.5).value()) };
                assert(index < layers_.size());
                return index;
            }

            auto const upper{ std::lower_bound(layers_.begin(), layers_.end(), coordinate,
                [](Layer const& layer, Position z) { return layer.position < z; }) };
            if (upper == layers_.begin())
                return 0;
            if (upper == layers_.end())
                return layers_.size() - 1;
            const auto lower{ std::prev(upper) };
            const auto closest{ coordinate - lower->position <= upper->position - coordinate
                ? lower : upper };
            return static_cast<std::size_t>(closest - layers_.begin());
        }

        Microstate const* crystal_{};
        std::vector<Element> elements_;
        math::Axis axis_{math::Axis::z};
        std::vector<Layer> layers_;
        Position origin_{};
        physics::Quantity<physics::dimension::Wavenumber> inverse_spacing_{};
        bool direct_{};
        std::filesystem::path root_;
    };
}
