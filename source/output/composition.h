#pragma once
#include "writer.h"
#include "kmc/simulation.h"
#include "microstate/atomic/atomic.h"
#include "utility/enums.h"
#include "utility/file.h"
#include <array>
#include <limits>
#include <vector>

namespace output
{
    template <microstate::IsAtomicMicrostate C>
    class Composition : public Writer
    {
    public:
        using MicrostateType = C;
        using Element = chemistry::Element;

        explicit Composition(std::filesystem::path const& root = {},
            std::vector<Element> selected_elements = {})
            : Writer{ root }, elements_{ std::move(selected_elements) } {}

    private:
        std::string_view name() const override { return "composition"; }

        Subscription subscriptions() const override
        {
            return Writer::subscriptions() | Subscription::selected | Subscription::processed;
        }

        void capture_init(kmc::Simulation const& simulation) override
        {
            crystal_ = &kmc::microstate_of<C>(simulation);
            counts_.fill(0);
            for (auto site : crystal_->sites())
                ++counts_[site.element()];
            if (elements_.empty())
                for (auto element : magic_enum::enum_values<Element>())
                    if (element != Element::none and counts_[element] != 0)
                        elements_.push_back(element);
        }

        void observe_selected(kmc::event::Record const& record) override
        {
            if (record.outcome == kmc::event::Outcome::accepted)
                for (std::size_t i{}; i < record.sites().size(); ++i)
                    before_[i] = crystal_->element(record.sites()[i]);
        }

        void observe_processed(kmc::event::Record const& record) override
        {
            if (record.outcome != kmc::event::Outcome::accepted)
                return;
            for (std::size_t i{}; i < record.sites().size(); ++i)
            {
                --counts_[before_[i]];
                ++counts_[crystal_->element(record.sites()[i])];
            }
        }

        void write_init(kmc::Simulation const&) override
        {
            std::string header{ default_header };
            for (auto element : elements_)
                std::format_to(std::back_inserter(header), ",{}_fraction", element);
            utility::file::write<utility::file::Type::csv>(writer_path(), header += '\n');
        }

        void write_snapshot(kmc::Simulation const& simulation) override
        {
            auto const occupied{ crystal_->size() - counts_[Element::none] };
            std::string line{ std::format("{},{:v:}", simulation.step(), simulation.time()) };
            for (auto element : elements_)
                std::format_to(std::back_inserter(line), ",{}", occupied == 0
                    ? std::numeric_limits<double>::quiet_NaN()
                    : static_cast<double>(counts_[element]) / occupied);
            utility::file::append<utility::file::Type::csv>(writer_path(), line += '\n');
        }

        C const* crystal_{};
        std::vector<Element> elements_;
        enums::array<Element, std::size_t> counts_{};
        std::array<Element, kmc::event::Location::capacity> before_{};
    };
}
