#pragma once
#include "types.h"
#include "bravais.h"
#include "physics/constants.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

// Local coordinates inside the shape range from [0, 0, 0] to (1, 1, 1)

// Shape is the abstract base class of all 3D geometric shapes in this library.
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

    constexpr Shape& move_by(math::Vector<3, Displacement> const& translation);
    constexpr Shape& move_by(math::Axis, Displacement);

    // Counterclockwise rotation around the axis
    constexpr Shape& rotate(math::Axis, Angle);

    // 3D rotation angles are alpha, beta, gamma (yaw, pitch, and roll), about axes z, y, x, respectively
    constexpr Shape& rotate(Angles const&);

    // Transforms world coordinates [m] to dimensionless local coordinates
    constexpr Coordinate coordinate(Position const&) const;

    // Transforms dimensionless local coordinates to world coordinates [m]
    constexpr Position position(Coordinate const&) const;

    // Checks if the shape contains the position in world coordinates [m]
    constexpr bool contains(Position const&) const;

    // Checks if the shape contains the position in dimensionless local coordinates
    constexpr virtual bool contains(Coordinate const&) const = 0;

    // Returns the dimensions [x,y,z] of the smallest cuboid containing the entire shape
    constexpr Parameters outer_cuboid() const;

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
    Position center_;
    Basis vectors_;
    // Cached for performance
    Parameters parameters_;   // Norms of the lattice vectors
    ReciprocalBasis reciprocal_basis_; // Inverse of the lattice vectors
};

// A Parallelepiped is a three-dimensional parallelogram defined by three
// edge vectors, that represent its width, height, and depth. The edges
// are arbitrary vectors in three-dimensional space, and their orientation
// defines the orientation of the shape.
class lattice::shape::Parallelepiped : public Shape
{
public:
    using Shape::contains;
    using Shape::Shape;
    constexpr bool contains(Coordinate const&) const override;
    constexpr Volume volume() const override;

    constexpr Parallelepiped& scale(math::Vector<3> const& scale);
    constexpr Parallelepiped& scale(Parameters const& min);

    constexpr SurfaceBasis surface_basis() const;
    constexpr Area surface_area(math::Axis) const;
    constexpr Area surface_area() const;

    // Returns the ratio of the volume of the parallelepiped to the product of its axes' lengths.
    constexpr Ratio relative_volume() const;

    constexpr bool is_cube() const;
    constexpr bool is_rectangular() const;
};

// Ellipsoid is an ellipsoidal shape defined by three arbitrarily oriented diameters.
// It can be considered a parallelepiped with rounded surfaces.
class lattice::shape::Ellipsoid : public Shape
{
public:
    using Shape::contains;
    using Shape::Shape;
    constexpr bool contains(Coordinate const&) const override;
    constexpr Volume volume() const override;

    constexpr Area surface_area() const;
};

// Cylindroid is a cylindrical shape defined by three parameters:
// the two diameters of the elliptic base and the height of the cylinder.
class lattice::shape::Cylindroid : public Shape
{
public:
    using Shape::contains;
    using Shape::Shape;
    constexpr bool contains(Coordinate const&) const override;
    constexpr Volume volume() const override;
};

// EllipticCone is a shape defined by three parameters:
// the two diameters of the elliptic base and the height of the cone.
// It is an elliptical cone that is symmetric around the z-axis.
class lattice::shape::EllipticCone : public Shape
{
public:
    using Shape::contains;
    using Shape::Shape;
    constexpr bool contains(Coordinate const&) const override;
    constexpr Volume volume() const override;
};

namespace lattice::shape
{
    namespace detail
    {
        inline constexpr auto is_inside = [](auto x) { return x >= 0 and x < 1; };
    }

    constexpr Shape& Shape::move_by(math::Vector<3, Displacement> const& translation)
    {
        center_ += translation;
        return *this;
    }

    constexpr Shape& Shape::move_by(math::Axis axis, Displacement displacement)
    {
        center_ += vectors_[axis].normalized().values() * displacement;
        return *this;
    }

    constexpr CoordinateBasis rotation(math::Axis axis, Angle angle)
    {
        auto c{ cos(angle).value() }, s{ sin(angle).value() };

        switch (axis)
        {
            case math::Axis::x:
                return {
                    unit::x,
                    Coordinate{ 0., c, -s },
                    Coordinate{ 0., s, c },
                };

            case math::Axis::y:
                return {
                    Coordinate{ c, 0., s },
                    unit::y,
                    Coordinate{ -s, 0., c },
                };

            case math::Axis::z:
                return {
                    Coordinate{ c, -s, 0. },
                    Coordinate{ s, c, 0. },
                    unit::z,
                };

            default: throw std::logic_error{ "invalid axis of rotation" };
        }
    }

    constexpr Shape& Shape::rotate(math::Axis axis, Angle angle)
    {
        set_vectors(vectors_.dot(rotation(axis, angle)));
        return *this;
    }

    constexpr Shape& Shape::rotate(Angles const& angles)
    {
        set_vectors(vectors_.dot(rotation(math::Axis::z, angles[math::Axis::z]))
                .dot(rotation(math::Axis::y, angles[math::Axis::y]))
                .dot(rotation(math::Axis::x, angles[math::Axis::x])));
        return *this;
    }

    constexpr Coordinate Shape::coordinate(Position const& position) const
    {
        return reciprocal_basis_.dot(position - center_).values() + site::center;
    }

    constexpr Position Shape::position(Coordinate const& coordinate) const
    {
        return center_ + vectors_.transpose_dot(coordinate - site::center);
    }

    constexpr bool Shape::contains(Position const& position) const
    {
        return contains(coordinate(position) - epsilon::coordinate);
    }

    constexpr Parameters Shape::outer_cuboid() const
    {
        constexpr math::Matrix vector_shifts{ math::Vector<2, int>{ 0, 1 }.cartesian_product() };

        auto corners{ vector_shifts.dot(vectors_) };

        return {
            physics::ensure_non_negative(corners.column(0).max() - corners.column(0).min()),
            physics::ensure_non_negative(corners.column(1).max() - corners.column(1).min()),
            physics::ensure_non_negative(corners.column(2).max() - corners.column(2).min()),
        };
    }

    constexpr Parallelepiped& Parallelepiped::scale(math::Vector<3> const& scale)
    {
        if (not std::ranges::all_of(scale, [](double factor) {
                return std::isfinite(factor) and factor > 0.0;
            }))
            throw std::invalid_argument{ "Shape scale factors must be finite and positive." };

        vectors_ *= scale;
        parameters_ = (parameters_ * scale).to<Parameter>();
        reciprocal_basis_ /= scale;
        return *this;
    }

    constexpr Parallelepiped& Parallelepiped::scale(Parameters const& min)
    {
        return scale(ceil(min / parameters_).values());
    }

    constexpr bool Parallelepiped::contains(Coordinate const& coordinate) const
    {
        return std::ranges::all_of(coordinate, detail::is_inside);
    }

    constexpr SurfaceBasis Parallelepiped::surface_basis() const { return reciprocal_basis_ * volume(); }

    constexpr Area Parallelepiped::surface_area(math::Axis axis) const { return surface_basis()[axis].norm().to<Area>(); }

    constexpr Area Parallelepiped::surface_area() const { return (2_ratio * surface_basis().norms().sum()).to<Area>(); }

    constexpr Volume Parallelepiped::volume() const
    {
        // Equivalent to the scalar triple product
        return abs(vectors_.determinant()).to<Volume>();
    }

    constexpr Ratio Parallelepiped::relative_volume() const { return (volume() / parameters_.product()).to<Ratio>(); }

    constexpr bool Parallelepiped::is_cube() const
    {
        return parameters_.x() == parameters_.y() and parameters_.y() == parameters_.z() and
               is_rectangular();
    }

    constexpr bool Parallelepiped::is_rectangular() const
    {
        return vectors_.dot(vectors_.transposed()).is_diagonal();
    }

    constexpr bool Ellipsoid::contains(Coordinate const& coordinate) const
    {
        return (coordinate - site::center).r_squared<3>() < math::square(0.5);
    }

    constexpr Volume Ellipsoid::volume() const { return (physics::constant::pi / 6_ratio * parameters_.product()).to<Volume>(); }

    // Approximation for nearly spherical ellipsoids
    // with a relative error of at most 1.178%
    // Based on: Simple approximation for surface area of an ellipsoid
    // https://www.johndcook.com/blog/2021/03/24/surface-area-ellipsoid/
    constexpr Area Ellipsoid::surface_area() const
    {
        constexpr auto p{ 1.6 };
        const auto l{ ((parameters_ / 2) / 1_m).values() };

        return 4_ratio * physics::constant::pi * math::square(1_m) *
               Ratio{ std::pow((std::pow(l.x() * l.y(), p) + std::pow(l.y() * l.z(), p) + std::pow(l.z() * l.x(), p)) / 3, 1 / p) };
    }

    constexpr bool Cylindroid::contains(Coordinate const& coordinate) const
    {
        return detail::is_inside(coordinate.z()) and
               (coordinate - site::center).r_squared<2>() < math::square(0.5);
    }

    constexpr Volume Cylindroid::volume() const { return (physics::constant::pi / 4_ratio * parameters_.product()).to<Volume>(); }

    constexpr bool EllipticCone::contains(Coordinate const& coordinate) const
    {
        return detail::is_inside(coordinate.z()) and
               (coordinate - site::center).r_squared<2>() < math::square(0.5 * (1 - coordinate.z()));
    }

    constexpr Volume EllipticCone::volume() const { return (physics::constant::pi / 12_ratio * parameters_.product()).to<Volume>(); }

    constexpr Parallelepiped cube(Length side) { return Parallelepiped{ Parameters::all(side.to<Parameter>()) }; }
    constexpr Parallelepiped cuboid(Length x, Length y, Length z)
    {
        return Parallelepiped{ Parameters{ x.to<Parameter>(), y.to<Parameter>(), z.to<Parameter>() } };
    }
    constexpr Parallelepiped sheet(Length height)
    {
        return Parallelepiped{ Parameters{ (1_Qm).to<Parameter>(), (1_Qm).to<Parameter>(), height.to<Parameter>() } };
    }
    constexpr Ellipsoid sphere(Length radius) { return Ellipsoid{ Parameters::all((radius * 2_ratio).to<Parameter>()) }; }
    constexpr Cylindroid cylinder(Length radius, Length height = 1_Qm)
    {
        return Cylindroid{ Parameters{ (radius * 2_ratio).to<Parameter>(), (radius * 2_ratio).to<Parameter>(), height.to<Parameter>() } };
    }
    constexpr EllipticCone cone(Length radius, Length height)
    {
        return EllipticCone{ Parameters{ (radius * 2_ratio).to<Parameter>(), (radius * 2_ratio).to<Parameter>(), height.to<Parameter>() } };
    }
}

template <>
struct std::formatter<lattice::shape::Shape> : public std::formatter<lattice::Basis>
{
    std::format_context::iterator format(lattice::shape::Shape const&, std::format_context&) const;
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
