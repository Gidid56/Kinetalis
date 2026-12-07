#pragma once
#include "dimensions.h"
#include "quantity.h"

namespace physics
{
    // Dimensionless number of objects.
    using Number = Quantity<Dimensionless, Reference::none, Domain::non_negative>;
    // Signed additive dimensionless number.
    using SignedNumber = Quantity<>;

    // Multiplicative dimensionless factor.
    using Factor = Quantity<Dimensionless, Reference::ratio, Domain::unrestricted>;
    // Ratio of two nonnegative quantities of the same kind.
    using Ratio = Quantity<Dimensionless, Reference::ratio, Domain::non_negative>;
    using PositiveRatio = Quantity<Dimensionless, Reference::ratio, Domain::positive>;
    // Dimensionless fraction of a whole.
    using Fraction = Quantity<Dimensionless, Reference::ratio, Domain::unit_interval>;

    using Probability = Fraction;
}

namespace physics::quantity
{
    // Ratio of two signed quantities of the same kind.
    using SignedRatio = Factor;
    using Coefficient = Factor;


    // Mass of a constituent divided by total mass.
    using MassFraction = Fraction;
    // Volume of a constituent divided by total volume.
    using VolumeFraction = Fraction;
    // Amount of substance of a constituent divided by total amount of substance.
    using MoleFraction = Fraction;
    // Fraction of a material volume occupied by voids.
    using Porosity = Fraction;
    // Relative deformation of a body.
    using Strain = SignedNumber;
    // Engineering strain relative to the original length.
    using EngineeringStrain = SignedNumber;
    // Logarithmic strain based on incremental deformation.
    using TrueStrain = SignedNumber;
    // Ratio of transverse to axial strain.
    using PoissonsRatio = SignedRatio;
    // Ratio of the speed of an object to the local speed of sound.
    using Mach = Ratio;
    // Ratio of light speed in vacuum to that in a medium.
    using RefractiveIndex = SignedRatio;
    // Permittivity relative to vacuum permittivity.
    using RelativePermittivity = SignedRatio;
    // Permeability relative to vacuum permeability.
    using RelativePermeability = SignedRatio;
    // Linear magnetic response of a material.
    using MagneticSusceptibility = SignedRatio;
    // Ratio between friction force and normal force.
    using CoefficientOfFriction = Ratio;
    // Fraction of black-body radiation emitted by a surface.
    using Emissivity = Fraction;
    // Fraction of incident radiation reflected by a surface.
    using Reflectance = Fraction;
    // Fraction of incident radiation transmitted through a material.
    using Transmittance = Fraction;

    // Ratio of circular arc length to radius.
    using PlaneAngle = Quantity<dimension::Angle>;
    // Nonnegative magnitude of a plane angle.
    using AngleMagnitude = Quantity<dimension::Angle, Reference::none, Domain::non_negative>;
    // Ratio of spherical surface area to radius squared.
    using SolidAngle = Quantity<dimension::SolidAngle, Reference::none, Domain::non_negative>;

    // Coordinate on a time axis relative to an epoch.
    using Time = Quantity<dimension::Time, Reference::zero>;
    // Signed difference between two time points.
    using TimeDifference = Quantity<dimension::Time>;
    // Nonnegative elapsed time.
    using Duration = Quantity<dimension::Time, Reference::none, Domain::non_negative>;

    // Duration of one cycle of a periodic process.
    using Period = Duration;
    // Time required for a quantity to fall to half its initial value.
    using HalfLife = Duration;
    // Mean lifetime of an unstable state or population.
    using MeanLifetime = Duration;

    // Number of periodic occurrences per unit time.
    using Frequency = Quantity<dimension::Frequency, Reference::none, Domain::non_negative>;
    // Rate of change of angular position.
    using AngularVelocity = Quantity<dimension::AngularVelocity>;
    // Number of nuclear decays per unit time.
    using Radioactivity = Frequency;
    // First-order exponential decay coefficient.
    using DecayConstant = Frequency;
    // Rate of deformation per unit time.
    using StrainRate = Quantity<dimension::Frequency>;
    // Rate of shear deformation per unit time.
    using ShearRate = StrainRate;
    // Rate of change of angular velocity.
    using AngularAcceleration = Quantity<dimension::AngularAcceleration>;

    // Position coordinate measured from a reference.
    using Position = Quantity<dimension::Length, Reference::zero>;
    // One-dimensional spatial extent.
    using Length = Quantity<dimension::Length, Reference::none, Domain::non_negative>;
    // Radius of a circle or sphere.
    using Radius = Length;
    // Diameter of a circle or sphere.
    using Diameter = Length;
    // Thickness of a layer or body.
    using Thickness = Length;
    // Spatial period of a wave.
    using Wavelength = Length;

    // Change in position.
    using Displacement = Quantity<dimension::Length>;
    // Magnitude of the separation between two positions.
    using Distance = Length;
    // Number of wave cycles per unit distance.
    using Wavenumber = Quantity<dimension::Wavenumber, Reference::none, Domain::non_negative>;
    // Spatial frequency vector magnitude.
    using Wavevector = Quantity<dimension::Wavevector, Reference::none, Domain::non_negative>;
    // Reciprocal focal length of an optical system.
    using OpticalPower = Quantity<dimension::Wavenumber>;
    // Extent of a surface.
    using Area = Quantity<dimension::Area, Reference::none, Domain::non_negative>;
    // Three-dimensional extent of a body or region.
    using Volume = Quantity<dimension::Volume, Reference::none, Domain::non_negative>;
    // Number of dimensionless entities per unit volume.
    using NumberDensity = Quantity<dimension::NumberDensity, Reference::none, Domain::non_negative>;
    // Time integral of displacement.
    using Absement = Quantity<dimension::Absement>;
    // Rate of change of position.
    using Velocity = Quantity<dimension::Velocity>;
    // Magnitude of velocity.
    using Speed = Quantity<dimension::Velocity, Reference::none, Domain::non_negative>;
    // Rate of change of velocity.
    using Acceleration = Quantity<dimension::Acceleration>;
    // Rate of change of acceleration.
    using Jerk = Quantity<dimension::Jerk>;
    // Fourth time derivative of position.
    using Jounce = Quantity<dimension::Jounce>;
    // Fifth time derivative of position.
    using Crackle = Quantity<dimension::Crackle>;
    // Sixth time derivative of position.
    using Pop = Quantity<dimension::Pop>;
    // Generic transport coefficient with dimensions of area per time.
    using Diffusivity = Quantity<dimension::Diffusivity>;
    // Thermal diffusivity governing heat spreading in a material.
    using ThermalDiffusivity = Diffusivity;
    // Momentum diffusivity of a fluid.
    using KinematicViscosity = Diffusivity;
    // Diffusion coefficient in Fickian transport.
    using DiffusionCoefficient = Diffusivity;
    // Volume transported per unit time.
    using VolumetricFlowRate = Quantity<dimension::VolumetricFlowRate>;

    // Resistance of a body to acceleration.
    using Mass = Quantity<dimension::Mass, Reference::none, Domain::non_negative>;
    // Mass per unit length.
    using LinearDensity = Quantity<dimension::LinearDensity, Reference::none, Domain::non_negative>;
    // Mass per unit area.
    using AreaDensity = Quantity<dimension::AreaDensity, Reference::none, Domain::non_negative>;
    // Mass per unit volume.
    using MassDensity = Quantity<dimension::MassDensity, Reference::none, Domain::non_negative>;
    // Mass transported per unit time.
    using MassFlowRate = Quantity<dimension::MassFlowRate>;
    // Mass transported through unit area per unit time.
    using MassFlux = Quantity<dimension::MassFlux>;
    // Mass per unit amount of substance.
    using MolarMass = Quantity<dimension::MolarMass, Reference::none, Domain::non_negative>;
    // Volume per unit mass.
    using SpecificVolume =
        Quantity<dimension::SpecificVolume, Reference::none, Domain::non_negative>;

    // Linear momentum of a body.
    using Momentum = Quantity<dimension::Momentum>;
    // Change in momentum accumulated over time.
    using Impulse = Momentum;
    // Explicit name for translational momentum.
    using LinearMomentum = Momentum;
    // Rate of change of momentum.
    using Force = Quantity<dimension::Force>;
    // Gravitational force acting on a body.
    using Weight = Force;
    // Apparent outward force in a rotating reference frame.
    using CentrifugalForce = Force;
    // Propulsive force produced by an engine or actuator.
    using Thrust = Force;
    // Resistive force opposing motion through a fluid.
    using Drag = Force;
    // Force component perpendicular to a flow direction.
    using Lift = Force;

    // Normal force per unit area in a fluid or solid.
    using Pressure = Quantity<dimension::Pressure>;
    // Internal force per unit area in a material.
    using Stress = Pressure;
    // Stress component normal to a plane.
    using NormalStress = Pressure;
    // Stress component tangential to a plane.
    using ShearStress = Pressure;
    // Energy stored or carried per unit volume.
    using EnergyDensity = Pressure;
    // Ratio of uniaxial stress to elastic strain.
    using YoungsModulus = Pressure;
    // Ratio of shear stress to shear strain.
    using ShearModulus = Pressure;
    // Resistance to uniform compression.
    using BulkModulus = Pressure;
    // Generic elastic stiffness expressed as stress per strain.
    using ElasticModulus = Pressure;
    // Resistance to local permanent indentation.
    using Hardness = Pressure;
    // Maximum tensile stress sustained by a material.
    using TensileStrength = Pressure;
    // Stress at the onset of plastic deformation.
    using YieldStrength = Pressure;
    // Maximum compressive stress sustained by a material.
    using CompressiveStrength = Pressure;
    // Stress associated with fracture under a specified loading mode.
    using FractureStrength = Pressure;
    // Reciprocal bulk modulus or pressure sensitivity of volume.
    using Compressibility = Quantity<dimension::Compressibility>;

    // Dynamic resistance of a fluid to shear deformation.
    using Viscosity = Quantity<dimension::Viscosity>;
    // Explicit name for dynamic viscosity.
    using DynamicViscosity = Viscosity;

    // Rotational inertia about an axis.
    using MomentOfInertia =
        Quantity<dimension::MomentOfInertia, Reference::none, Domain::non_negative>;
    // Rotational analogue of linear momentum.
    using AngularMomentum = Quantity<dimension::AngularMomentum>;
    // Intrinsic angular momentum.
    using Spin = AngularMomentum;
    // Energy-time or momentum-length action.
    using Action = Quantity<dimension::Action>;

    // Mechanical or thermodynamic energy.
    using Energy = Quantity<dimension::Energy>;
    // Energy transferred by a force through a displacement.
    using Work = Energy;
    // Energy transferred because of a temperature difference.
    using Heat = Energy;
    // Moment of force about an axis.
    using Torque = Quantity<dimension::Torque>;
    // Microscopic and macroscopic energy stored within a system.
    using InternalEnergy = Energy;
    // Thermodynamic energy including pressure-volume work.
    using Enthalpy = Energy;
    // Gibbs free energy of a system.
    using GibbsFreeEnergy = Energy;
    // Helmholtz free energy of a system.
    using HelmholtzFreeEnergy = Energy;

    // Energy per unit mass.
    using SpecificEnergy = Quantity<dimension::SpecificEnergy>;
    // Internal energy per unit mass.
    using SpecificInternalEnergy = SpecificEnergy;
    // Enthalpy per unit mass.
    using SpecificEnthalpy = SpecificEnergy;
    // Gibbs free energy per unit mass.
    using SpecificGibbsFreeEnergy = SpecificEnergy;
    // Helmholtz free energy per unit mass.
    using SpecificHelmholtzFreeEnergy = SpecificEnergy;
    // Absorbed ionizing-radiation energy per unit mass.
    using AbsorbedDose = Quantity<dimension::SpecificEnergy, Reference::none, Domain::non_negative>;
    // Dose weighted for biological effectiveness.
    using DoseEquivalent = AbsorbedDose;
    // Generic radioactive dose expressed as energy per mass.
    using RadioactiveDose = AbsorbedDose;

    // Power per unit mass.
    using SpecificPower = Quantity<dimension::SpecificPower>;
    // Rate of absorbed dose.
    using AbsorbedDoseRate =
        Quantity<dimension::SpecificPower, Reference::none, Domain::non_negative>;

    // Energy per unit amount of substance.
    using MolarEnergy = Quantity<dimension::MolarEnergy>;
    // Partial molar Gibbs free energy of a species.
    using ChemicalPotential = MolarEnergy;
    // Enthalpy per unit amount of substance.
    using MolarEnthalpy = MolarEnergy;
    // Gibbs free energy per unit amount of substance.
    using MolarGibbsFreeEnergy = MolarEnergy;
    // Helmholtz free energy per unit amount of substance.
    using MolarHelmholtzFreeEnergy = MolarEnergy;

    // Rate of energy transfer.
    using Power = Quantity<dimension::Power>;
    // Electromagnetic power emitted into unit solid angle.
    using RadiantIntensity =
        Quantity<dimension::RadiantIntensity, Reference::none, Domain::non_negative>;
    // Total radiant power emitted or received.
    using RadiantFlux = Quantity<dimension::Power, Reference::none, Domain::non_negative>;
    // Rate of heat transfer.
    using HeatFlowRate = Power;
    // Mechanical work performed per unit time.
    using MechanicalPower = Power;
    // Electrical energy transferred per unit time.
    using ElectricalPower = Power;
    // Acoustic energy transferred per unit time.
    using AcousticPower = RadiantFlux;

    // Power transported through unit area.
    using Intensity = Quantity<dimension::Intensity, Reference::none, Domain::non_negative>;
    // Incident radiant power per unit area.
    using Irradiance = Intensity;
    // Radiant power per projected area and unit solid angle.
    using Radiance = Quantity<dimension::Radiance, Reference::none, Domain::non_negative>;
    // Radiant power leaving a surface per unit area.
    using RadiantExitance = Intensity;
    // Heat flow through unit area.
    using HeatFluxDensity = Quantity<dimension::Intensity>;
    // Energy transported through unit area per unit time.
    using EnergyFluxDensity = HeatFluxDensity;

    // Energy change per unit surface area.
    using SurfaceTension = Quantity<dimension::SurfaceTension>;
    // Surface free energy per unit area.
    using SurfaceEnergyDensity = SurfaceTension;

    // Absolute thermodynamic temperature.
    using AbsoluteTemperature =
        Quantity<dimension::Temperature, Reference::zero, Domain::non_negative>;
    // Difference between two temperatures.
    using TemperatureDifference = Quantity<dimension::Temperature>;
    // Spatial rate of change of temperature.
    using TemperatureGradient = Quantity<dimension::TemperatureGradient>;
    // Relative length change per unit temperature change.
    using LinearThermalExpansionCoefficient = Quantity<dimension::ThermalExpansionCoefficient>;
    // Relative volume change per unit temperature change.
    using VolumetricThermalExpansionCoefficient = LinearThermalExpansionCoefficient;
    // Entropy of a system.
    using Entropy = Quantity<dimension::Entropy>;
    // Heat required per unit temperature change.
    using HeatCapacity = Entropy;
    // Heat capacity per unit mass.
    using SpecificHeatCapacity = Quantity<dimension::SpecificHeatCapacity>;
    // Entropy per unit mass.
    using SpecificEntropy = SpecificHeatCapacity;
    // Entropy per unit amount of substance.
    using MolarEntropy = Quantity<dimension::MolarEntropy>;
    // Heat capacity per unit amount of substance.
    using MolarHeatCapacity = MolarEntropy;
    // Heat capacity per unit volume.
    using VolumetricHeatCapacity = Quantity<dimension::VolumetricHeatCapacity>;
    // Conductive heat-flow coefficient of a material.
    using ThermalConductivity = Quantity<dimension::ThermalConductivity>;
    // Heat-transfer coefficient across a surface.
    using HeatTransferCoefficient = Quantity<dimension::HeatTransferCoefficient>;
    // Thermal conductance of a body or interface.
    using ThermalConductance = Quantity<dimension::ThermalConductance>;
    // Resistance of a body or interface to heat flow.
    using ThermalResistance = Quantity<dimension::ThermalResistance>;
    // Material property corresponding to thermal resistance per geometry.
    using ThermalResistivity = Quantity<dimension::ThermalResistivity>;

    // Rate of flow of electric charge.
    using ElectricCurrent = Quantity<dimension::ElectricCurrent>;
    // Magnetomotive force around a magnetic circuit.
    using MagnetomotiveForce = ElectricCurrent;
    // Electric charge.
    using ElectricCharge = Quantity<dimension::ElectricCharge>;
    // Electric current per unit cross-sectional area.
    using CurrentDensity = Quantity<dimension::CurrentDensity>;
    // Electric charge per unit length.
    using LinearChargeDensity = Quantity<dimension::LinearChargeDensity>;
    // Electric charge per unit area.
    using SurfaceChargeDensity = Quantity<dimension::ElectricDisplacementField>;
    // Electric displacement field.
    using ElectricDisplacementField = SurfaceChargeDensity;
    // Electric polarization density.
    using Polarization = SurfaceChargeDensity;
    // Electric charge per unit volume.
    using ElectricChargeDensity = Quantity<dimension::ElectricChargeDensity>;
    // Electric charge multiplied by separation distance.
    using ElectricDipoleMoment = Quantity<dimension::ElectricDipoleMoment>;
    // Force per unit electric charge.
    using ElectricFieldStrength = Quantity<dimension::ElectricFieldStrength>;
    // Energy per unit electric charge.
    using ElectricPotential = Quantity<dimension::ElectricPotential, Reference::zero>;
    // Electric potential difference between two points.
    using Voltage = Quantity<dimension::ElectricPotential>;
    // Source-generated electric potential difference.
    using ElectromotiveForce = Voltage;
    // Opposition to direct electric current.
    using ElectricalResistance = Quantity<dimension::ElectricalResistance>;
    // Opposition to alternating electric current.
    using Impedance = ElectricalResistance;
    // Reactive component of impedance.
    using Reactance = ElectricalResistance;
    // Resistance normalized by conductor geometry.
    using ElectricalResistivity = Quantity<dimension::ElectricalResistivity>;
    // Reciprocal of electrical resistance.
    using ElectricalConductance = Quantity<dimension::ElectricalConductance>;
    // Reciprocal of impedance.
    using Admittance = ElectricalConductance;
    // Reciprocal of electrical resistivity.
    using ElectricalConductivity = Quantity<dimension::ElectricalConductivity>;
    // Charge stored per unit electric potential.
    using Capacitance = Quantity<dimension::Capacitance>;
    // Electric displacement response to electric field.
    using Permittivity = Quantity<dimension::Permittivity>;

    // Magnetic dipole moment per unit volume.
    using Magnetization = Quantity<dimension::Magnetization>;
    // Magnetic field strength H.
    using MagneticFieldStrength = Quantity<dimension::MagneticFieldStrength>;
    // Magnetic dipole moment.
    using MagneticMoment = Quantity<dimension::MagneticMoment>;
    // Surface integral of magnetic flux density.
    using MagneticFlux = Quantity<dimension::MagneticFlux>;
    // Magnetic flux per unit area.
    using MagneticFluxDensity = Quantity<dimension::MagneticFluxDensity>;
    // Magnetic flux linkage per unit current.
    using Inductance = Quantity<dimension::Inductance>;
    // Magnetic response coefficient relating B and H.
    using Permeability = Quantity<dimension::Permeability>;
    // Opposition of a magnetic circuit to magnetic flux.
    using Reluctance = Quantity<dimension::Reluctance>;

    // Amount of substance measured in moles.
    using AmountOfSubstance =
        Quantity<dimension::AmountOfSubstance, Reference::none, Domain::non_negative>;
    // Amount of substance per unit volume.
    using MolarConcentration =
        Quantity<dimension::MolarConcentration, Reference::none, Domain::non_negative>;
    // Volume per unit amount of substance.
    using MolarVolume = Quantity<dimension::MolarVolume, Reference::none, Domain::non_negative>;
    // Reaction extent change per unit volume and time.
    using ReactionRate = Quantity<dimension::ReactionRate>;
    // Catalytic activity per unit volume.
    using CatalyticActivityConcentration =
        Quantity<dimension::ReactionRate, Reference::none, Domain::non_negative>;
    // Amount of substance transformed per unit time by a catalyst.
    using CatalyticActivity =
        Quantity<dimension::CatalyticActivity, Reference::none, Domain::non_negative>;

    // Photometric luminous intensity of a source.
    using LuminousIntensity =
        Quantity<dimension::LuminousIntensity, Reference::none, Domain::non_negative>;
    // Photometric power weighted by human visual response.
    using LuminousFlux = Quantity<dimension::LuminousFlux, Reference::none, Domain::non_negative>;
    // Luminous flux incident per unit area.
    using Illuminance = Quantity<dimension::Illuminance, Reference::none, Domain::non_negative>;
    // Luminous flux produced per unit radiant power.
    using LuminousEfficacy =
        Quantity<dimension::LuminousEfficacy, Reference::none, Domain::non_negative>;
    // Luminous intensity per projected unit area.
    using Luminance = Quantity<dimension::Luminance, Reference::none, Domain::non_negative>;

    // Phase of a periodic quantity.
    using PhaseAngle = PlaneAngle;
    // Angular rate of a periodic process.
    using AngularFrequency =
        Quantity<dimension::AngularVelocity, Reference::none, Domain::non_negative>;
    // Angular spatial frequency.
    using AngularWavenumber = Quantity<dimension::Wavevector>;
    // Time integral of torque.
    using AngularImpulse = AngularMomentum;
    // Rate of change of angular acceleration.
    using AngularJerk = Quantity<dimension::AngularJerk>;
}
