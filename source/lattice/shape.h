#pragma once
#include <format>
#include <ranges>
#include "types.h"
#include "bravais.h"
#include "physics/constants.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

// Local coordinates inside the shape range from [0, 0, 0] to (1, 1, 1)

class lattice::shape::Shape
{
public:
    constexpr explicit Shape(lattice::Basis const& vectors, Position const& center = {})
        : center_{ center },
          vectors_{ vectors },
          parameters_{ vectors.norms() },
          reciprocal_basis_{ vectors.transpose_invert() }
    { }
    constexpr explicit Shape(Parameters const& parameters, Position const& center = {})
        : Shape{ math::Matrix<3>::identity() * parameters, center }
    { }
    constexpr virtual ~Shape() = default;

    constexpr Shape& move_by(math::Vector<3, Displacement> const& translation)
    {
        center_ += translation;
        return *this;
    }
    constexpr Shape& move_by(math::Axis axis, Displacement displacement)
    {
        center_ += vectors_[axis].normalized() * displacement;
        return *this;
    }

    // Counterclockwise rotation around the axis
    constexpr Shape& rotate(math::Axis axis, Angle angle)
    {
        set_vectors(vectors_.dot(CoordinateBasis::rotation(axis, angle.value())));
        return *this;
    }

    // 3D rotation angles are alpha, beta, gamma (yaw, pitch, and roll), about axes z, y, x, respectively
    constexpr Shape& rotate(Angles const& angles)
    {
        set_vectors(vectors_.dot(CoordinateBasis::rotation(math::Axis::z, angles[math::Axis::z].value()))
                .dot(CoordinateBasis::rotation(math::Axis::y, angles[math::Axis::y].value()))
                .dot(CoordinateBasis::rotation(math::Axis::x, angles[math::Axis::x].value())));
        return *this;
    }

    // Transforms world coordinates [m] to dimensionless local coordinates
    constexpr Coordinate coordinate(Position const& position) const
    {
        return reciprocal_basis_.dot(position - center_).values() + site::center;
    }

    // Transforms dimensionless local coordinates to world coordinates [m]
    constexpr Position position(Coordinate const& coordinate) const
    {
        return center_ + vectors_.transpose_dot(coordinate - site::center);
    }

    // Checks if the shape contains the position in world coordinates [m]
    constexpr bool contains(Position const& position) const { return contains(coordinate(position)); }

    // Checks if the shape contains the position in dimensionless local coordinates
    constexpr virtual bool contains(Coordinate const&) const = 0;

    // Returns the dimensions [x,y,z] of the smallest cuboid containing the entire shape
    constexpr Parameters outer_cuboid() const
    {
        constexpr math::Matrix vector_shifts{ math::Vector<2, int>{ 0, 1 }.cartesian_product() };

        auto corners{ vector_shifts.dot(vectors_) };

        return DisplacementVector{
            corners.column(0).max() - corners.column(0).min(),
            corners.column(1).max() - corners.column(1).min(),
            corners.column(2).max() - corners.column(2).min(),
        }.to<Parameter>();
    }

    virtual constexpr Volume volume() const = 0;

    constexpr void set_origin(Position const& center) { center_ = center; }
    constexpr void set_vectors(Basis const& vectors)
    {
        vectors_ = vectors;
        parameters_ = vectors.norms();
        reciprocal_basis_ = vectors.transpose_invert();
    }

    constexpr auto& center() const { return center_; }
    constexpr auto& vectors() const { return vectors_; }
    constexpr auto& parameters() const { return parameters_; }
    constexpr auto& reciprocal_basis() const { return reciprocal_basis_; }

protected:
    static constexpr bool is_inside(double coordinate)
    {
        constexpr auto tolerance{ 4 * math::default_relative_tolerance<double>() };
        return coordinate >= -tolerance and coordinate < 1. - tolerance;
    }

    static constexpr bool is_inside_radius(double distance_squared, double radius)
    {
        constexpr auto tolerance{ 4 * math::default_relative_tolerance<double>() };
        return radius > tolerance and distance_squared < math::square(radius - tolerance);
    }

    Position center_;
    Basis vectors_;
    // Cached for performance
    Parameters parameters_;   // Norms of the lattice vectors
    ReciprocalBasis reciprocal_basis_; // Inverse of the lattice vectors
};

class lattice::shape::Parallelepiped : public Shape
{
public:
    using Shape::contains;
    using Shape::Shape;
    constexpr bool contains(Coordinate const& coordinate) const override
    {
        return std::ranges::all_of(coordinate, is_inside);
    }
    constexpr Volume volume() const override { return abs(vectors_.determinant()); }

    constexpr Parallelepiped& scale(math::Vector<3> const& scale)
    {
        for (double factor : scale)
            physics::validate<physics::Domain::positive>(factor);

        vectors_ *= scale;
        // The positive scale factors were checked above; retain the magnitude domain.
        parameters_ = (parameters_ * scale).to<Parameter>();
        reciprocal_basis_ /= scale;
        return *this;
    }
    constexpr Parallelepiped& scale(Parameters const& min) { return scale(ceil(min / parameters_).values()); }

    constexpr SurfaceBasis surface_basis() const { return reciprocal_basis_ * volume(); }
    constexpr Area surface_area(math::Axis axis) const { return surface_basis()[axis].norm(); }
    constexpr Area surface_area() const { return 2u * surface_basis().norms().sum(); }

    // Returns the ratio of the volume of the parallelepiped to the product of its axes' lengths.
    constexpr Ratio relative_volume() const { return volume() / parameters_.product(); }

    constexpr bool is_cube() const
    {
        return parameters_.x() == parameters_.y() and parameters_.y() == parameters_.z() and
               is_rectangular();
    }
    constexpr bool is_rectangular() const
    {
        const auto normalized{ vectors_.normalized_rows().values() };
        return normalized.dot(normalized.transposed()).is_close(
            CoordinateBasis::identity(), 4 * math::default_relative_tolerance<double>(), 0.0);
    }
};

class lattice::shape::Ellipsoid : public Shape
{
public:
    using Shape::contains;
    using Shape::Shape;
    constexpr bool contains(Coordinate const& coordinate) const override
    {
        return is_inside_radius((coordinate - site::center).r_squared<3>(), 0.5);
    }
    constexpr Volume volume() const override { return physics::constant::pi / 6u * parameters_.product(); }

    // Ellipsoid surface-area approximation (relative error about 1.178%):
    // https://www.johndcook.com/blog/2021/03/24/surface-area-ellipsoid/
    constexpr Area surface_area() const
    {
        constexpr auto p{ 1.6 };
        const auto semiaxes{ ((parameters_ / 2u) / 1_m).values() };

        return 4u * physics::constant::pi * math::square(1_m) *
               Ratio{ std::pow((std::pow(semiaxes.x() * semiaxes.y(), p) + std::pow(semiaxes.y() * semiaxes.z(), p) + std::pow(semiaxes.z() * semiaxes.x(), p)) / 3, 1 / p) };
    }
};

class lattice::shape::Cylindroid : public Shape
{
public:
    using Shape::contains;
    using Shape::Shape;
    constexpr bool contains(Coordinate const& coordinate) const override
    {
        return is_inside(coordinate.z()) and
               is_inside_radius((coordinate - site::center).r_squared<2>(), 0.5);
    }
    constexpr Volume volume() const override { return physics::constant::pi / 4u * parameters_.product(); }
};

class lattice::shape::EllipticCone : public Shape
{
public:
    using Shape::contains;
    using Shape::Shape;
    constexpr bool contains(Coordinate const& coordinate) const override
    {
        return is_inside(coordinate.z()) and
               is_inside_radius((coordinate - site::center).r_squared<2>(), 0.5 * (1 - coordinate.z()));
    }
    constexpr Volume volume() const override { return physics::constant::pi / 12u * parameters_.product(); }
};

namespace lattice::shape
{
    constexpr Parallelepiped cube(Length side) { return Parallelepiped{ Parameters::all(side) }; }
    constexpr Parallelepiped cuboid(Length x, Length y, Length z)
    {
        return Parallelepiped{ Parameters{ x, y, z } };
    }
    constexpr Parallelepiped sheet(Length thickness)
    {
        return Parallelepiped{ Parameters{ 1_Qm, 1_Qm, thickness } };
    }
    constexpr Ellipsoid sphere(Radius radius) { return Ellipsoid{ Parameters::all(radius * 2u) }; }
    constexpr Cylindroid cylinder(Radius radius, Length height = 1_Qm)
    {
        return Cylindroid{ Parameters{ radius * 2u, radius * 2u, height } };
    }
    constexpr EllipticCone cone(Radius radius, Length height)
    {
        return EllipticCone{ Parameters{ radius * 2u, radius * 2u, height } };
    }
}

template <>
struct std::formatter<lattice::shape::Shape> : public std::formatter<lattice::Basis>
{
    std::format_context::iterator format(lattice::shape::Shape const& shape, std::format_context& context) const
    {
        auto out{ context.out() };
        out = std::format_to(out, "\tvectors\n");
        context.advance_to(out);
        return std::formatter<lattice::Basis>::format(shape.vectors(), context);
    }
};

template <>
struct std::formatter<lattice::shape::Parallelepiped> : public std::formatter<lattice::Shape>
{
};
template <>
struct std::formatter<lattice::shape::Ellipsoid> : public std::formatter<lattice::Shape>
{
};
template <>
struct std::formatter<lattice::shape::Cylindroid> : public std::formatter<lattice::Shape>
{
};
template <>
struct std::formatter<lattice::shape::EllipticCone> : public std::formatter<lattice::Shape>
{
};
