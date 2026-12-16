#pragma once
#include <concepts>
#include <ranges>
#include <stdexcept>
#include "functions.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <functional>
#include <tuple>
#include <type_traits>
#include <utility>

namespace math
{
    template <typename Scalar_, std::size_t N>
    using RawVector = Scalar_ const (&)[N];

    template <std::size_t N, typename Scalar_ = double>
    requires(N >= 1)
    class Vector
    {
    public:
        using Type = Scalar_;
        using Data = std::array<Scalar_, N>;

    protected:
        Data data_{};

    public:
        constexpr Vector() = default;

        explicit constexpr Vector(Data const& data) : data_{ data } { }

        template <typename... Args_>
        requires(sizeof...(Args_) == N and (std::constructible_from<Scalar_, Args_ &&> and ...))
        constexpr Vector(Args_&&... args) : data_{ static_cast<Scalar_>(std::forward<Args_>(args))... }
        { }

        template <typename Value_, auto... I>
        requires(sizeof...(I) == N and std::constructible_from<Scalar_, Value_ const&>)
        constexpr Vector(RawVector<Value_, sizeof...(I)> vector, std::index_sequence<I...>)
            : data_{ static_cast<Scalar_>(vector[I])... }
        { }

        template <typename Other_>
        requires std::convertible_to<Other_ const&, Scalar_>
        constexpr Vector(Vector<N, Other_> const& other)
        {
            for (std::size_t i = 0; i < N; ++i)
                data_[i] = other[i];
        }

        template <typename Other_>
        requires requires(Scalar_& target, Other_ const& source) { target = source; }
        constexpr Vector& operator=(Vector<N, Other_> const& other)
        {
            for (std::size_t i = 0; i < N; ++i)
                data_[i] = other[i];

            return *this;
        }

        static constexpr Vector all(Scalar_ const& value)
        {
            Vector vector;
            std::ranges::fill(vector.data_, value);
            return vector;
        }

        static constexpr Vector unit(Axis axis) requires std::constructible_from<Scalar_, int>
        {
            Vector vector{};
            vector[axis] = Scalar_{ 1 };
            return vector;
        }
        static constexpr Vector unit_x() requires(N >= 1) { return unit(Axis::x); }
        static constexpr Vector unit_y() requires(N >= 2) { return unit(Axis::y); }
        static constexpr Vector unit_z() requires(N >= 3) { return unit(Axis::z); }
        static constexpr Vector unit_w() requires(N >= 4) { return unit(Axis::w); }

        template <typename OtherScalar_>
        requires requires(Scalar_ a, OtherScalar_ b) { { a == b } -> std::convertible_to<bool>; }
        constexpr bool operator==(Vector<N, OtherScalar_> const& other) const
        {
            for (std::size_t i{}; i < N; ++i)
                if (not (data_[i] == other[i]))
                    return false;
            return true;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_ a, OtherScalar_ b) { a <=> b; }
        constexpr auto operator<=>(Vector<N, OtherScalar_> const& other) const
        {
            using Result = decltype(Scalar_{} <=> OtherScalar_{});
            for (std::size_t i{}; i < N; ++i)
                if (auto comparison = data_[i] <=> other[i]; comparison != 0)
                    return comparison;
            return Result::equivalent;
        }

        constexpr Scalar_& x() requires(N >= 1) { return data_[0]; }
        constexpr Scalar_& y() requires(N >= 2) { return data_[1]; }
        constexpr Scalar_& z() requires(N >= 3) { return data_[2]; }
        constexpr Scalar_& w() requires(N >= 4) { return data_[3]; }

        constexpr Scalar_ const& x() const requires(N >= 1) { return data_[0]; }
        constexpr Scalar_ const& y() const requires(N >= 2) { return data_[1]; }
        constexpr Scalar_ const& z() const requires(N >= 3) { return data_[2]; }
        constexpr Scalar_ const& w() const requires(N >= 4) { return data_[3]; }

        static constexpr std::size_t axis_index(Axis axis)
        {
            std::size_t index{};

            switch (axis)
            {
                case Axis::x: index = 0; break;
                case Axis::y: index = 1; break;
                case Axis::z: index = 2; break;
                case Axis::w: index = 3; break;

                default: throw std::invalid_argument{ "Axis is not a Cartesian coordinate axis." };
            }
            if (index >= N)
                throw std::out_of_range{ "Axis exceeds vector dimension." };
            return index;
        }

        constexpr Scalar_& operator[](std::size_t i) { return data_[i]; }
        constexpr Scalar_ const& operator[](std::size_t i) const { return data_[i]; }

        constexpr Scalar_& operator[](Axis axis) { return data_[axis_index(axis)]; }
        constexpr Scalar_ const& operator[](Axis axis) const { return data_[axis_index(axis)]; }

        constexpr Data& data() noexcept { return data_; }
        constexpr Data const& data() const noexcept { return data_; }

        constexpr auto begin() noexcept { return data_.begin(); }
        constexpr auto end() noexcept { return data_.end(); }

        constexpr auto begin() const noexcept { return data_.begin(); }
        constexpr auto end() const noexcept { return data_.end(); }

        [[nodiscard]] static constexpr std::size_t size() noexcept { return N; }

        template <auto first, auto last>
        constexpr auto partial_sum() const requires(first >= 0 and first < last and last <= N)
        {
            if constexpr (first + 1 == last)
                return data_[first];
            else
            {
                detail::Sum<Scalar_> result{ data_[first] + data_[first + 1] };
                for (auto i{ first + 2 }; i < last; ++i)
                    result += data_[i];
                return result;
            }
        }
        constexpr auto sum() const { return this->partial_sum<0, N>(); }

        template <auto first, auto last>
        constexpr auto partial_product() const requires(first >= 0 and first < last and last <= N)
        {
            if constexpr (first + 1 == last)
                return data_[first];
            else
                return data_[first] * this->partial_product<first + 1, last>();
        }
        constexpr auto product() const { return this->partial_product<0, N>(); }

        template <typename To_ = double>
        constexpr auto mean() const
        {
            if constexpr (detail::IsScalarValued<Scalar_>)
                return this->sum() / this->size();
            else
                return this->sum() / static_cast<To_>(this->size());
        }

        constexpr auto min() const { return std::ranges::min(data_); }
        constexpr auto max() const { return std::ranges::max(data_); }

        constexpr bool is_zero() const
        {
            return std::ranges::all_of(data_, [](auto const& a) { return a == Scalar_{ 0 }; });
        }

        template <auto dim>
        constexpr auto r_squared() const requires(dim >= 0 and dim <= N)
        {
            detail::Sum<decltype(square(Scalar_{}))> r_squared{};
            for (std::size_t i{}; i < dim; ++i)
                r_squared += square(data_[i]);
            return r_squared;
        }
        constexpr auto norm_squared() const { return this->r_squared<N>(); }

        constexpr auto norm() const
        {
            using std::sqrt;
            return sqrt(this->norm_squared());
        }
        constexpr auto& normalize() requires std::floating_point<Scalar_>
        {
            const auto length{ norm() };

            if (length == Scalar_{} or not detail::finite_if_supported(length))
                throw std::domain_error{ "Cannot normalize a vector with a zero or nonfinite norm." };

            return *this /= length;
        }
        constexpr auto normalized() const
        {
            const auto length{ norm() };

            if (length == decltype(length){} or not detail::finite_if_supported(length))
                throw std::domain_error{ "Cannot normalize a vector with a zero or nonfinite norm." };

            return *this / length;
        }

        template <typename OtherValue_>
        constexpr auto dot(Vector<N, OtherValue_> const& other) const
        {
            detail::Sum<decltype(Scalar_{} * OtherValue_{})> dot_product{};
            for (std::size_t i{}; i < N; ++i)
                dot_product += data_[i] * other[i];
            return dot_product;
        }
        template <typename OtherValue_>
        constexpr auto cross(Vector<N, OtherValue_> const& other) const requires(N == 3)
        {
            return Vector<N, decltype(Scalar_{} * OtherValue_{} - Scalar_{} * OtherValue_{})>{
                this->y() * other.z() - this->z() * other.y(),
                this->z() * other.x() - this->x() * other.z(),
                this->x() * other.y() - this->y() * other.x(),
            };
        }

        constexpr auto cartesian_product() const
        {
            Vector<math::power(N, 3), Vector<3, Scalar_>> cartesian_product{};

            std::size_t index{};
            for (auto x : data_)
                for (auto y : data_)
                    for (auto z : data_)
                        cartesian_product[index++] = { x, y, z };

            return cartesian_product;
        }

        // Half-open integer bounds; x varies fastest by default.
        template <bool x_fastest = true>
        constexpr auto cartesian_range(Vector const& lower = {}) const
            requires(N == 3 and std::integral<Scalar_>)
        {
            constexpr auto first{x_fastest ? 2 : 0};
            constexpr auto last{x_fastest ? 0 : 2};
            return std::views::cartesian_product(
                std::views::iota(lower[first], data_[first]),
                std::views::iota(lower[1], data_[1]),
                std::views::iota(lower[last], data_[last]))
                | std::views::transform([](auto const& point) {
                    return Vector{std::get<first>(point), std::get<1>(point), std::get<last>(point)};
                });
        }

        template <typename OtherScalar_, typename... Tolerances_>
        requires requires(Scalar_ a, OtherScalar_ b, Tolerances_... tolerances) {
            detail::compare_close(a, b, tolerances...);
        }
        constexpr bool is_close(Vector<N, OtherScalar_> const& other, Tolerances_ const&... tolerances) const
        {
            for (std::size_t i{}; i < N; ++i)
                if (not detail::compare_close(data_[i], other[i], tolerances...))
                    return false;
            return true;
        }

        template <typename To_>
        requires detail::IsElementCastable<To_, Scalar_>
        constexpr auto to() const
        {
            return transform([](Scalar_ const& value) { return detail::element_cast<To_>(value); });
        }

        constexpr auto values() const requires detail::IsScalarValued<Scalar_>
        {
            return transform([](Scalar_ const& value) { return value.value(); });
        }

        template <auto... options>
        requires (sizeof...(options) > 0) and requires(Scalar_ const& value) {
            value.template as<options...>();
        }
        constexpr auto to() const
        {
            return transform([](Scalar_ const& value) { return value.template as<options...>(); });
        }

        template <typename Operation_>
        constexpr auto transform(Operation_ operation) const
        {
            using Result = std::remove_cvref_t<std::invoke_result_t<Operation_&, Scalar_ const&>>;
            Vector<N, Result> result;
            for (std::size_t i{}; i < N; ++i)
                result[i] = std::invoke(operation, data_[i]);
            return result;
        }

        template <typename OtherScalar_, typename Operation_>
        constexpr auto transform(Vector<N, OtherScalar_> const& other, Operation_ operation) const
        {
            using Result = std::remove_cvref_t<std::invoke_result_t<Operation_&, Scalar_ const&, OtherScalar_ const&>>;
            Vector<N, Result> result;
            for (std::size_t i{}; i < N; ++i)
                result[i] = std::invoke(operation, data_[i], other[i]);
            return result;
        }

        constexpr auto deref() const requires requires(Scalar_ const& value) { *value; }
        {
            using Result = std::decay_t<decltype(*data_[0])>;
            Vector<N, Result> dereferenced;
            for (std::size_t i{}; i < N; ++i)
                dereferenced[i] = *data_[i];
            return dereferenced;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a += b; }
        constexpr auto& operator+=(Vector<N, OtherScalar_> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] += other[i];
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a -= b; }
        constexpr auto& operator-=(Vector<N, OtherScalar_> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] -= other[i];
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a += b; }
        constexpr auto& operator+=(OtherScalar_ const& other)
        {
            for (auto& value : data_)
                value += other;
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a -= b; }
        constexpr auto& operator-=(OtherScalar_ const& other)
        {
            for (auto& value : data_)
                value -= other;
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a *= b; }
        constexpr auto& operator*=(OtherScalar_ const& other)
        {
            for (auto& value : data_)
                value *= other;
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a /= b; }
        constexpr auto& operator/=(OtherScalar_ const& other)
        {
            for (auto& value : data_)
                value /= other;
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a *= b; }
        constexpr auto& operator*=(Vector<N, OtherScalar_> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] *= other[i];
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a /= b; }
        constexpr auto& operator/=(Vector<N, OtherScalar_> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] /= other[i];
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_ a, OtherScalar_ b) { a + b; }
        constexpr auto operator+(Vector<N, OtherScalar_> const& other) const
        {
            return transform(other, std::plus{});
        }

        template <typename OtherScalar_>
        requires requires(Scalar_ a, OtherScalar_ b) { a - b; }
        constexpr auto operator-(Vector<N, OtherScalar_> const& other) const
        {
            return transform(other, std::minus{});
        }

        template <typename OtherScalar_>
        requires requires(Scalar_ a, OtherScalar_ b) { a + b; }
        constexpr auto operator+(OtherScalar_ const& other) const
        {
            return transform([&](Scalar_ const& value) { return value + other; });
        }

        template <typename OtherScalar_>
        requires requires(Scalar_ a, OtherScalar_ b) { a - b; }
        constexpr auto operator-(OtherScalar_ const& other) const
        {
            return transform([&](Scalar_ const& value) { return value - other; });
        }

        template <typename OtherValue_>
        requires (not requires { typename OtherValue_::Data; }) and requires(Scalar_ a, OtherValue_ b) { a * b; }
        constexpr auto operator*(OtherValue_ other) const
        {
            Vector<N, decltype(Scalar_{} * OtherValue_{})> product;
            for (std::size_t i{}; i < N; ++i)
                product[i] = data_[i] * other;
            return product;
        }
        template <typename OtherValue_>
        requires (not requires { typename OtherValue_::Data; }) and requires(Scalar_ a, OtherValue_ b) { a / b; }
        constexpr auto operator/(OtherValue_ other) const
        {
            Vector<N, decltype(Scalar_{} / OtherValue_{})> quotient;
            for (std::size_t i{}; i < N; ++i)
                quotient[i] = data_[i] / other;
            return quotient;
        }

        template <typename OtherValue_>
        constexpr auto operator*(Vector<N, OtherValue_> const& other) const
        {
            Vector<N, decltype(Scalar_{} * OtherValue_{})> product;
            for (std::size_t i{}; i < N; ++i)
                product[i] = data_[i] * other[i];
            return product;
        }
        template <typename OtherValue_>
        constexpr auto operator/(Vector<N, OtherValue_> const& other) const
        {
            Vector<N, decltype(Scalar_{} / OtherValue_{})> quotient;
            for (std::size_t i{}; i < N; ++i)
                quotient[i] = data_[i] / other[i];
            return quotient;
        }

        template <typename OtherScalar_>
        requires (not requires { typename OtherScalar_::Data; }) and requires(OtherScalar_ a, Scalar_ b) { a * b; }
        friend constexpr auto operator*(OtherScalar_ const& left, Vector const& right)
        {
            return right.transform([&](Scalar_ const& value) { return left * value; });
        }

        constexpr auto operator-() const
        {
            return transform([](Scalar_ const& value) { return -value; });
        }

        friend constexpr Vector min(Vector const& left, Vector const& right)
        {
            return left.transform(right, [](auto const& lhs, auto const& rhs) {
                return std::min(lhs, rhs);
            });
        }

        friend constexpr Vector max(Vector const& left, Vector const& right)
        {
            return left.transform(right, [](auto const& lhs, auto const& rhs) {
                return std::max(lhs, rhs);
            });
        }

        inline friend constexpr auto abs(Vector const& vector)
        {
            return vector.transform([](Scalar_ const& value) {
                using std::abs;
                if constexpr (std::unsigned_integral<Scalar_>) return value;
                else return abs(value);
            });
        }

        inline friend constexpr auto floor(Vector const& vector)
        {
            return vector.transform([](Scalar_ const& value) {
                using std::floor;
                return floor(value);
            });
        }

        inline friend constexpr auto ceil(Vector const& vector)
        {
            return vector.transform([](Scalar_ const& value) {
                using std::ceil;
                return ceil(value);
            });
        }

        inline friend constexpr auto round(Vector const& vector)
        {
            return vector.transform([](Scalar_ const& value) {
                using std::round;
                return round(value);
            });
        }
    };

    template <typename... Ts_>
    Vector(Ts_... ts) -> Vector<sizeof...(ts), std::common_type_t<Ts_...>>;
}

template <std::size_t N, typename Scalar_, class Char_>
struct std::formatter<math::Vector<N, Scalar_>, Char_> : std::formatter<Scalar_, Char_>
{
    using Base = std::formatter<Scalar_, Char_>;
    using Vector = math::Vector<N, Scalar_>;

    template <class FormatContext_>
    auto format(Vector const& vector, FormatContext_& context) const
    {
        auto out{ std::format_to(context.out(), "[") };

        context.advance_to(out);
        out = Base::format(vector[0], context);

        for (std::size_t i{ 1 }; i < N; ++i)
        {
            out = std::format_to(out, ", ");
            context.advance_to(out);
            out = Base::format(vector[i], context);
        }
        return std::format_to(out, "]");
    }
};
