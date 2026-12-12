#pragma once
#include <cstddef>
#include <filesystem>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include "kmc/observer.h"
#include "descriptor_format.h"
#include "kmc/simulation.h"
#include "utility/file.h"

#include <concepts>
#include <fstream>
#include <vector>
#include <stdexcept>

namespace kmc::observers
{
    template <class SimulationT>
    class KineticActivity : public kmc::Observer<SimulationT>
    {
    public:
        explicit KineticActivity(std::filesystem::path const& root = {}) : root_{ root } {}
        using typename kmc::Observer<SimulationT>::Subscription;
        using ModelT = typename SimulationT::ModelType;

        using Descriptor = typename ModelT::KineticsType::Descriptor;

        struct Accumulation
        {
            double activity_fraction{};
            physics::quantity::TimeDifference activity_time{};
        };

        struct Data
        {
            // Indexed by registered RateClassKey; key zero is reserved.
            std::vector<Accumulation> classes;
            physics::quantity::TimeDifference residence_time{};
            std::size_t samples{};
        };

        auto const& last_data() const noexcept { return last_data_; }

        void describe(simulation::Observables& out) const override
        {
            auto& plot = out.plot("Kinetic activity by class", simulation::ObservableKind::distribution,
                "Activity fraction", "", "Kinetic class");
            simulation::ObservableCurve selected{"Attempt-weighted", {}, {}};
            simulation::ObservableCurve weighted{"Time-weighted", {}, {}};
            if (last_data_.samples and last_data_.residence_time.value() > 0.0)
                for (std::size_t i{1}; i < last_data_.classes.size(); ++i)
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
            { ModelT::KineticsType::static_key(descriptor) } ->
                std::convertible_to<kmc::RateClassKey>;
        };

        std::string_view name() const override { return "kinetic_activity"; }
        bool requires_class_counts() const override { return true; }

        void initialize(SimulationT const& simulation) override
        {
            simulation_ = &simulation;
            model_ = &simulation.model();
            last_time_ = simulation.time();
            last_data_ = {};
            accumulation_ = {};
            accumulation_.classes.resize(simulation.kinetics().kinetic_classes().size());
            class_header_.clear();
            class_columns_ = {};

            if (root_.empty()) return;
            class_header_ = header(simulation, *model_);
            class_columns_ = simulation.kinetics().kinetic_classes().size() - 1;
            utility::file::write<utility::file::Type::csv>(
                (root_ / name()) / "activity", class_header_ + '\n');
            utility::file::write<utility::file::Type::csv>(
                (root_ / name()) / "time_weighted_activity", class_header_ + '\n');
        }

        Subscription subscriptions() const override
        {
            return Subscription::snapshot | Subscription::selected;
        }

        void observe_selected(kmc::event::Record const&) override
        {
            auto const& simulation{ *simulation_ };
            auto const delta{ simulation.time() - last_time_ };
            last_time_ = simulation.time();

            auto const& classes{ simulation.kinetics().kinetic_classes() };
            auto const& counts{ simulation.class_counts() };
            kmc::Rate total{};

            for (std::size_t i{ 1 }; i < classes.size(); ++i)
                if (counts[i] != 0)
                    total += counts[i] * classes[i].rate;

            if (total <= kmc::Rate{})
                return;

            accumulation_.classes.resize(classes.size());
            for (std::size_t i{ 1 }; i < classes.size(); ++i)
            {
                auto const& kinetic_class{ classes[i] };
                if (counts[i] == 0 or not kinetic_class.is_initialized())
                    continue;

                auto const fraction{ counts[i] * kinetic_class.rate / total };
                auto& value{ accumulation_.classes[i] };
                value.activity_fraction += fraction.value();
                value.activity_time += fraction * delta;
            }

            accumulation_.residence_time += delta;
            ++accumulation_.samples;
        }

        void snapshot(SimulationT const& simulation) override
        {
            std::swap(last_data_, accumulation_);
            accumulation_.classes.clear();
            accumulation_.residence_time = {};
            accumulation_.samples = {};

            if (root_.empty()) return;
            if (last_data_.samples == 0 or
                last_data_.residence_time <= physics::quantity::TimeDifference{})
                return;

            if constexpr (not fixed_class_range)
            {
                // Only dynamically assigned keys require schema growth.
                auto const new_header{ header(simulation, *model_) };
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

        static std::string header(SimulationT const& simulation, ModelT const& model)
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
                        model.kinetics().descriptor(static_cast<kmc::RateClassKey>(key))));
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

        SimulationT const* simulation_{};
        ModelT const* model_{};
        kmc::Time last_time_{};
        Data last_data_{}, accumulation_{};
        std::string class_header_;
        std::size_t class_columns_{};
        std::filesystem::path root_;
    };
}
