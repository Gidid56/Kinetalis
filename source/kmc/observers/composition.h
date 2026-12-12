#pragma once
#include "kmc/observer.h"
#include "kmc/simulation.h"
#include "microstate/atomic/atomic.h"
#include "utility/enums.h"
#include "utility/file.h"
#include <limits>
#include <utility>
#include <vector>

namespace kmc::observers
{
    template <class SimulationT>
    class Composition : public kmc::Observer<SimulationT>
    {
    public:
        void describe(simulation::Observables& out) const override
        {
            auto& plot = out.plot("Composition", simulation::ObservableKind::history,
                "Occupied-site fraction");
            for (auto element : elements_)
                plot.curves.push_back({std::string{magic_enum::enum_name(element)}, {}, {fraction(element)}});
        }
        explicit Composition(std::filesystem::path const& root = {}) : root_{ root } {}
        using typename kmc::Observer<SimulationT>::Subscription;
        using C = typename SimulationT::MicrostateType;
        static_assert(microstate::IsAtomicMicrostate<C>);
        using MicrostateType = C;

        using Element = chemistry::Element;

        auto& set_elements(std::vector<Element> selected_elements)
        {
            elements_ = std::move(selected_elements);
            return *this;
        }

        auto const& counts() const noexcept { return counts_; }
        auto const& elements() const noexcept { return elements_; }

        double fraction(Element element) const
        {
            const auto occupied{ crystal_ ? crystal_->size() - counts_[Element::none] : 0 };
            return occupied == 0 ? std::numeric_limits<double>::quiet_NaN()
                : static_cast<double>(counts_[element]) / occupied;
        }

    private:
        std::string_view name() const override { return "composition"; }

        Subscription subscriptions() const override
        {
            return Subscription::snapshot | Subscription::selected | Subscription::processed;
        }

        void initialize(SimulationT const& simulation) override
        {
            crystal_ = &simulation.microstate();
            counts_.fill(0);
            for (auto site : crystal_->sites())
                ++counts_[site.element()];
            if (elements_.empty())
                for (auto element : magic_enum::enum_values<Element>())
                    if (element != Element::none and counts_[element] != 0)
                        elements_.push_back(element);

            if (root_.empty()) return;
            std::string header{ "key:step,time/s" };
            for (auto element : elements_)
                std::format_to(std::back_inserter(header), ",{}_fraction", element);
            utility::file::write<utility::file::Type::csv>((root_ / name()), header += '\n');
        }

        void observe_selected(kmc::event::Record const& record) override
        {
            if (record.outcome == kmc::event::Outcome::accepted)
                for (auto index : record.sites())
                    --counts_[crystal_->element(index)];
        }

        void observe_processed(kmc::event::Record const& record) override
        {
            if (record.outcome == kmc::event::Outcome::accepted)
                for (auto index : record.sites())
                    ++counts_[crystal_->element(index)];
        }

        void snapshot(SimulationT const& simulation) override
        {
            if (root_.empty()) return;
            std::string line{ std::format("{},{:v:}", simulation.step(), simulation.time()) };
            for (auto element : elements_)
                std::format_to(std::back_inserter(line), ",{}", fraction(element));
            utility::file::append<utility::file::Type::csv>((root_ / name()), line += '\n');
        }

        C const* crystal_{};
        std::vector<Element> elements_;
        enums::array<Element, std::size_t> counts_{};
        std::filesystem::path root_;
    };
}
