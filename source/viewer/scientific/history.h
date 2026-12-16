#pragma once
#include "viewer/synchronization/sample_buffer.h"
#include <map>
#include <vector>
#include <string>
#include <algorithm>
#include <utility>
#include <cstddef>

namespace viewer
{
    using Coordinate = simulation::observable::Coordinate;

    inline std::optional<double> coordinate(simulation::observable::Coordinates const& sample, Coordinate axis)
    {
        switch (axis)
        {
            case Coordinate::steps: return static_cast<double>(sample.step);
            case Coordinate::attempts: return static_cast<double>(sample.attempts);
            case Coordinate::physical_time: return sample.time_seconds;
            case Coordinate::sweeps: return sample.sweeps;
            case Coordinate::runtime: return sample.runtime_seconds;
        }
        return {};
    }

    // Owned exclusively by the rendering thread. Each observer/plot identity is
    // independent, and each curve keeps its actual snapshot coordinates.
    class ScientificHistory
    {
    public:
        struct Curve
        {
            std::vector<simulation::observable::Coordinates> coordinates;
            std::vector<double> x, y;
        };

        struct Panel
        {
            simulation::observable::Plot descriptor;
            std::map<std::string, Curve> curves;
            Coordinate axis{ Coordinate::steps };
            bool log_x{}, log_y{};
            std::size_t decimated{};
        };

        using Key = std::pair<std::size_t, std::string>;

        explicit ScientificHistory(std::size_t limit = 20'000) : limit_{std::max(std::size_t{2}, limit)} {}
        void clear()
        {
            panels.clear();
            scalars.clear();
            order.clear();
            dropped = 0;
            progress = {};
        }

        void consume(SampleBuffer::Batch batch)
        {
            if (batch.progress)
                progress = std::move(*batch.progress);
            dropped += batch.dropped;
            for (auto& sample : batch.samples)
            {
                scalars[sample.source] = { sample.observer, std::move(sample.data.scalars) };
                for (auto& plot : sample.data.plots)
                {
                    Key key{ sample.source, plot.name };
                    auto [it, inserted] = panels.try_emplace(key);
                    auto& panel = it->second;
                    const auto kind = plot.kind;
                    auto curves = std::move(plot.curves);
                    if (inserted)
                    {
                        order.push_back(key);
                        panel.axis = coordinate(sample.coordinates, plot.default_coordinate).has_value()
                            ? plot.default_coordinate : Coordinate::steps;
                        panel.log_x = plot.log_x;
                        panel.log_y = plot.log_y;
                        panel.descriptor = std::move(plot);
                    }

                    if (kind != simulation::observable::Kind::history)
                        panel.curves.clear();
                    for (auto& curve : curves)
                    {
                        auto& dest = panel.curves[curve.label];
                        if (kind == simulation::observable::Kind::history)
                        {
                            if (curve.y.size() != 1)
                                continue;
                            if (dest.y.size() >= limit_)
                            {
                                // Keep the first, alternate interior samples and
                                // the newest endpoint. Never alter measurement data.
                                std::size_t write{ 1 };
                                for (std::size_t read{ 2 }; read + 1 < dest.y.size(); read += 2)
                                {
                                    dest.y[write] = dest.y[read];
                                    dest.coordinates[write++] = dest.coordinates[read];
                                }
                                // With very small limits retain the newest sample
                                // by replacing the final retained point below.
                                if (write + 1 < limit_)
                                {
                                    dest.y[write] = dest.y.back();
                                    dest.coordinates[write++] = dest.coordinates.back();
                                }
                                panel.decimated += dest.y.size() - write;
                                dest.y.resize(write);
                                dest.coordinates.resize(write);
                            }
                            dest.y.push_back(curve.y.front());
                            dest.coordinates.push_back(sample.coordinates);
                        }
                        else if (curve.x.size() == curve.y.size())
                        {
                            dest.x = std::move(curve.x);
                            dest.y = std::move(curve.y);
                        }
                    }
                }
            }
        }

        std::map<Key, Panel> panels;
        std::vector<Key> order;
        std::map<std::size_t, std::pair<std::string, std::vector<std::pair<std::string, std::string>>>> scalars;
        Progress progress;
        std::size_t dropped{};

    private:
        std::size_t limit_;
    };
}
