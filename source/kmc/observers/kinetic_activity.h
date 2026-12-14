#pragma once
#include <cstddef>
#include <filesystem>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include "kmc/observer.h"
#include "activity.h"
#include "kmc/types.h"
#include "kmc/simulation.h"
#include "utility/file.h"

#include <concepts>
#include <fstream>
#include <vector>
#include <stdexcept>

namespace kmc::observers
{
    template <class Simulation_>
    class KineticActivity : public kmc::Observer<Simulation_>
    {
    public:
        explicit KineticActivity(std::filesystem::path const& root = {}) : root_{ root } {}
        using Model = typename Simulation_::Model;

        using Descriptor = typename Model::Kinetics::Descriptor;

        using Accumulation = Activity::Accumulation;
        using Data = Activity::Data;

        auto const& last_data() const noexcept { return last_data_; }

        void describe(simulation::Observables& out) const override
        {
            auto& plot = out.distribution("Kinetic activity by class", "Activity fraction", "", "Kinetic class");
            simulation::observable::Curve selected{"Attempt-weighted", {}, {}};
            simulation::observable::Curve weighted{"Time-weighted", {}, {}};
            if (last_data_.samples and last_data_.residence_time.value() > 0.0)
                for (std::size_t i{ 1 }; i < last_data_.classes.size(); ++i)
                {
                    selected.x.push_back(static_cast<double>(i));
                    weighted.x.push_back(static_cast<double>(i));
                    selected.y.push_back(last_data_.classes[i].activity_fraction / last_data_.samples);
                    weighted.y.push_back((last_data_.classes[i].activity_time / last_data_.residence_time).value());
                }
            plot.curves.push_back(std::move(selected));
            plot.curves.push_back(std::move(weighted));
        }

    private:
        // Static-key kinetics can enumerate every descriptor without creating
        // or activating its rate cache. Dynamically keyed models cannot.
        static constexpr bool fixed_class_range = requires(Descriptor const& descriptor) {
            { Model::Kinetics::static_key(descriptor) } ->
                std::convertible_to<kmc::RateClassKey>;
        };

        std::string_view name() const override { return "kinetic_activity"; }
        bool requires_class_counts(kmc::ProcessId) const override { return true; }

        void initialize(Simulation_ const& simulation) override
        {
            simulation_ = &simulation;
            last_data_ = {};
            auto const& classes{ simulation.kinetics().kinetic_classes() };
            auto const& counts{ simulation.class_counts() };
            activity_.reset(simulation.time(), classes.size());
            for (std::size_t key{ 1 }; key < classes.size(); ++key)
                activity_.set(static_cast<RateClassKey>(key), (counts[key] * classes[key].rate).value());

            class_header_.clear();
            class_columns_ = {};

            if (root_.empty())
                return;
            class_header_ = header(simulation);
            class_columns_ = simulation.kinetics().kinetic_classes().size() - 1;
            utility::file::write<utility::file::Type::csv>(
                (root_ / name()) / "activity", class_header_ + '\n');
            utility::file::write<utility::file::Type::csv>(
                (root_ / name()) / "time_weighted_activity", class_header_ + '\n');
        }

        bool observes_selected() const override { return true; }
        bool observes_processed() const override { return true; }

        void observe_selected(kmc::event::Record const&) override
        {
            activity_.sample(simulation_->time(), simulation_->rate_tree().rate_sum());
        }

        void observe_processed(kmc::event::Record const&) override
        {
            auto const& classes{ simulation_->kinetics().kinetic_classes() };
            auto const& counts{ simulation_->class_counts() };
            activity_.resize(classes.size());
            for (auto key : simulation_->changed_class_keys())
                activity_.set(key, (counts[key] * classes[key].rate).value());
        }

        void snapshot(Simulation_ const& simulation) override
        {
            activity_.snapshot(last_data_);

            if (root_.empty())
                return;
            if (last_data_.samples == 0 or
                last_data_.residence_time <= physics::quantity::TimeDifference{})
                return;

            if constexpr (not fixed_class_range)
            {
                // Only dynamically assigned keys require schema growth.
                auto const new_header{ header(simulation) };
                if (new_header != class_header_)
                {
                    auto const new_columns{ simulation.kinetics().kinetic_classes().size() - 1 };
                    if (new_columns < class_columns_)
                        throw std::logic_error{ "Kinetic class count shrank during output." };
                    auto const extra{ new_columns - class_columns_ };
                    replace_header((root_ / name()) / "activity", new_header, extra);
                    replace_header((root_ / name()) / "time_weighted_activity", new_header, extra);
                    class_header_ = new_header;
                    class_columns_ = new_columns;
                }
            }

            auto const prefix{ std::format("{},{:v:}", simulation.step(), simulation.time()) };
            auto const samples{ static_cast<double>(last_data_.samples) };
            std::string activity{ prefix };
            std::string weighted{ prefix };

            for (std::size_t i{ 1 }; i < simulation.kinetics().kinetic_classes().size(); ++i)
            {
                if constexpr (not fixed_class_range)
                    if (not simulation.kinetics().kinetic_classes()[i].is_initialized())
                    {
                        activity += ',';
                        weighted += ',';
                        continue;
                    }

                auto const value{ i < last_data_.classes.size()
                    ? last_data_.classes[i] : Accumulation{} };

                std::format_to(std::back_inserter(activity), ",{}",
                    value.activity_fraction / samples);
                std::format_to(std::back_inserter(weighted), ",{}",
                    value.activity_time / last_data_.residence_time);
            }
            utility::file::append<utility::file::Type::csv>(
                (root_ / name()) / "activity", activity + '\n');
            utility::file::append<utility::file::Type::csv>(
                (root_ / name()) / "time_weighted_activity", weighted + '\n');
        }

        static std::string header(Simulation_ const& simulation)
        {
            std::string text{ "key:step,time/s" };
            auto const& classes{ simulation.kinetics().kinetic_classes() };
            for (std::size_t key{ 1 }; key < classes.size(); ++key)
            {
                if constexpr (not fixed_class_range)
                    if (not classes[key].is_initialized())
                    {
                        std::format_to(std::back_inserter(text), ",not_encountered_{}", key);
                        continue;
                    }

                std::format_to(std::back_inserter(text), ",{}",
                    DescriptorFormat<Descriptor>::label(
                        simulation.kinetics().descriptor(static_cast<kmc::RateClassKey>(key))));
            }
            return text;
        }

        static void replace_header(std::filesystem::path path, std::string_view new_header,
                                   std::size_t extra_columns)
        {
            path.replace_extension(magic_enum::enum_name(utility::file::Type::csv));
            auto temporary{ path };
            temporary += ".tmp";
            {
                auto input{ utility::file::wait_for_read(path) };
                std::string old_header;
                if (not std::getline(input, old_header))
                    throw std::runtime_error{ "Cannot replace empty kinetic activity CSV header." };
                auto output{ utility::file::wait_for_open<std::ofstream>(
                    temporary, std::ios_base::out | std::ios_base::trunc) };
                output << new_header << '\n';
                for (std::string line; std::getline(input, line);)
                {
                    output << line;
                    for (std::size_t i{}; i < extra_columns; ++i)
                        output.put(',');
                    output.put('\n');
                }
                if (input.bad() or not output)
                    throw std::runtime_error{ "Failed to rewrite kinetic activity CSV." };
            }
            std::filesystem::rename(temporary, path);
        }

        Simulation_ const* simulation_{};
        Activity activity_;
        Data last_data_{};
        std::string class_header_;
        std::size_t class_columns_{};
        std::filesystem::path root_;
    };
}
