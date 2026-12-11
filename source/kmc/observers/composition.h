#pragma once
#include "kmc/observer.h"
#include "kmc/simulation.h"
#include "microstate/atomic/measurements/composition.h"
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
        explicit Composition(std::filesystem::path const& root = {}) : root_{ root } {}
        using typename kmc::Observer<SimulationT>::Subscription;
        using C = typename SimulationT::MicrostateType;
        static_assert(microstate::IsAtomicMicrostate<C>);
        using MicrostateType = C;

        using Element = chemistry::Element;

        auto& set_elements(std::vector<Element> selected_elements)
        {
            measurement_.set_elements(std::move(selected_elements));
            return *this;
        }

        auto const& measurement() const noexcept { return measurement_; }

    private:
        std::string_view name() const override { return "composition"; }

        Subscription subscriptions() const override
        {
            return Subscription::snapshot | Subscription::selected | Subscription::processed;
        }

        void initialize(SimulationT const& simulation) override
        {
            crystal_ = &simulation.microstate();
            measurement_.initialize(*crystal_);

            if (root_.empty()) return;
            std::string header{ "key:step,time/s" };
            for (auto element : measurement_.elements())
                std::format_to(std::back_inserter(header), ",{}_fraction", element);
            utility::file::write<utility::file::Type::csv>((root_ / name()), header += '\n');
        }

        void observe_selected(kmc::event::Record const& record) override
        {
            if (record.outcome == kmc::event::Outcome::accepted)
                measurement_.remove(*crystal_, record.sites());
        }

        void observe_processed(kmc::event::Record const& record) override
        {
            if (record.outcome == kmc::event::Outcome::accepted)
                measurement_.add(*crystal_, record.sites());
        }

        void snapshot(SimulationT const& simulation) override
        {
            if (root_.empty()) return;
            std::string line{ std::format("{},{:v:}", simulation.step(), simulation.time()) };
            for (auto element : measurement_.elements())
                std::format_to(std::back_inserter(line), ",{}", measurement_.fraction(element, crystal_->size()));
            utility::file::append<utility::file::Type::csv>((root_ / name()), line += '\n');
        }

        C const* crystal_{};
        microstate::atomic::measurements::Composition<C> measurement_;
        std::filesystem::path root_;
    };
}
