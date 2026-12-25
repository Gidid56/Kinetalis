#pragma once
#include "catalysis/adsorption.h"
#include "catalysis/zgb.h"
#include "dealloying/model.h"
#include "magnetism/model.h"
#include "physics/format.h"
#include <format>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace campaign_browser
{
    using Parameters = std::vector<std::pair<std::string, std::string>>;

    inline Parameters parameters(study::dealloying::Model const& model)
    {
        using study::dealloying::Event;
        auto const& kinetics = model.kinetics();
        auto const& electro = kinetics.electrochemical_parameters();
        auto prefactor = [&](Event event) {
            auto const& rate = electro.prefactors.at(event);
            return rate ? std::format("{:Hz;.8g}", *rate) : std::string{"k_B T / h"};
        };
        Parameters rows{
            {"Applied potential", std::format("{:V}", kinetics.potential())},
            {"Temperature", std::format("{:K}", kinetics.temperature())},
            {"Reference potential", std::format("{:V}", electro.reference_potential)},
            {"Charge transfer coefficient", std::format("{}", electro.charge_transfer_coefficient.value())},
            {"Bond energy", std::format("{:meV}", kinetics.bond_parameters().bond_energy)},
            {"Dissolution prefactor", prefactor(Event::dissolution)},
            {"Diffusion prefactor", prefactor(Event::diffusion)},
            {"Clamp activation energy", electro.clamp_activation_energy ? "Yes" : "No"}
        };
        if (auto const& modulation = kinetics.modulation())
        {
            auto const& d = modulation->descriptor;
            rows.emplace_back("Modulated class", std::format("{} {}{}", magic_enum::enum_name(d.event),
                d.element, static_cast<unsigned>(d.coordination)));
            rows.emplace_back("Rate multiplier", std::format("{}", modulation->ratio.value()));
        }
        return rows;
    }

    inline Parameters parameters(study::catalysis::AdsorptionModel const& model)
    {
        auto const& k = model.kinetics();
        return {
            {"Temperature", std::format("{:K}", k.temperature())},
            {"CO pressure", std::format("{:bar}", k.pressure())},
            {"Adsorption free energy", std::format("{:eV}", k.delta_g())},
            {"Site area", std::format("{}", k.area())},
            {"Adsorption rate", std::format("{:Hz;.6g}", k.adsorption_rate())},
            {"Desorption rate", std::format("{:Hz;.6g}", k.desorption_rate())}
        };
    }

    inline Parameters parameters(study::catalysis::ZGBModel const& model)
    {
        using namespace study::catalysis;
        using enum process::Category;
        auto const& k = model.kinetics();
        // The square lattice has two undirected nearest-neighbor pairs per site.
        auto const carbon = k.rate({adsorption, co}).value();
        auto const oxygen_flux = 2 * k.rate({dissociative_adsorption, oxygen}).value();
        auto const total = carbon + oxygen_flux;
        return {
            {"CO impingement fraction", total > 0 ? std::format("{:.10g}", carbon / total) : "Undefined"},
            {"CO adsorption per vacancy", std::format("{:.6g}", carbon)},
            {"O2 adsorption per pair", std::format("{:.6g}", oxygen_flux / 2)},
            {"Time unit", "Arbitrary"}
        };
    }

    template <class Spin, class Hamiltonian>
    Parameters parameters(study::magnetism::Model<Spin, Hamiltonian> const& model)
    {
        auto const& h = model.hamiltonian();
        Parameters rows{{"Temperature", std::format("{:K}", model.temperature())}};
        if constexpr (requires { h.parameters().exchange; })
            rows.emplace_back("Exchange", std::format("{:meV}", h.parameters().exchange));
        if constexpr (requires { h.parameters().dmi; h.parameters().anisotropy; h.magnetic_field(); })
        {
            rows.emplace_back("Magnetic field", std::format("{:T}", h.magnetic_field().strength()));
            rows.emplace_back("Anisotropy", std::format("{:meV}", h.parameters().anisotropy));
            rows.emplace_back("DMI", std::format("{:meV}", h.parameters().dmi));
        }
        return rows;
    }

    // Custom models may have no viewer-specific parameters.
    inline Parameters parameters(auto const&) { return {}; }

    inline Parameters setup_parameters(auto const& setup)
    {
        auto rows = parameters(setup.model);
        if (!setup.geometry) return rows;
        auto const& geometry = *setup.geometry;
        if (auto lengths = std::get_if<lattice::Parameters>(&geometry.scale))
            rows.emplace_back("Requested size", std::format("{:nm;.6g} x {:nm;.6g} x {:nm;.6g}",
                lengths->x(), lengths->y(), lengths->z()));
        else
        {
            auto const& cells = std::get<math::Vector<3>>(geometry.scale);
            rows.emplace_back("Cell counts", std::format("{} x {} x {}", cells.x(), cells.y(), cells.z()));
        }
        auto const& axis = geometry.orientation;
        rows.emplace_back("Orientation", std::format("({} {} {})", axis.x(), axis.y(), axis.z()));
        rows.emplace_back("Neighbor cutoff", std::format("{:pm;.6g}", geometry.neighbor_cutoff));
        return rows;
    }
}
