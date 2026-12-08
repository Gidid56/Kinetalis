#pragma once
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include "writer.h"
#include "kmc/event.h"
#include "lattice/types.h"
#include <array>
#include <vector>

class output::CompositionProfile : public output::Writer
{
public:
    using Element = chemistry::Element;
    using Position = physics::quantity::Position;
    static constexpr auto active_elements{ lattice::active_elements };

    struct Layer
    {
        Position position{};
        std::size_t site_count{};
        // Last entry counts vacancies.
        std::array<std::size_t, active_elements.size() + 1> populations{};

        std::size_t count(Element element) const;
        double fraction(Element element) const
        {
            return static_cast<double>(count(element)) / site_count;
        }
    };

    explicit CompositionProfile(std::filesystem::path const& root = {},
        math::Axis axis = math::Axis::z);

    auto const& layers() const noexcept { return layers_; }
    bool uses_direct_indexing() const noexcept { return direct_; }

    Subscription subscriptions() const override
    {
        return Writer::subscriptions() | Subscription::selected | Subscription::processed;
    }

    void capture_init(kmc::Simulation const&) override;
    void observe_selected(kmc::event::Record const&) override;
    void observe_processed(kmc::event::Record const&) override;

private:
    std::string_view name() const override { return "composition_profile"; }
    std::string settings() const override;
    void write_init(kmc::Simulation const&) override;
    void write_snapshot(kmc::Simulation const&) override;

    static std::size_t element_index(Element);
    std::size_t layer_index(Position coordinate) const;

    struct Pending
    {
        std::size_t layer{};
        Element element{};
    };

    math::Axis axis_;
    std::vector<Layer> layers_;
    Position origin_{};
    physics::Quantity<physics::dimension::Wavenumber> inverse_spacing_{};
    bool direct_{};
    std::array<Pending, kmc::event::Location::capacity> pending_{};
    std::size_t pending_count_{};
};
