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
#include <type_traits>
#include <utility>

namespace math
{
    template <typename T, std::size_t N>
    using RawVector = T const (&)[N];

    template <std::size_t N, typename T = double>
    requires(N >= 1)
    class Vector
    {
    public:
        using Type = T;
        using Data = std::array<T, N>;

    protected:
        Data data_{};

    public:
        constexpr Vector() = default;

        explicit constexpr Vector(Data const& data) : data_{ data } { }

        template <typename... Args>
        requires(sizeof...(Args) == N and (std::constructible_from<T, Args &&> and ...))
        constexpr Vector(Args&&... args) : data_{ static_cast<T>(std::forward<Args>(args))... }
        { }

        template <typename Value, auto... I>
        requires(sizeof...(I) == N and std::constructible_from<T, Value const&>)
        constexpr Vector(RawVector<Value, sizeof...(I)> vector, std::index_sequence<I...>)
            : data_{ static_cast<T>(vector[I])... }
        { }

        template <typename Other>
        requires std::convertible_to<Other const&, T>
        constexpr Vector(Vector<N, Other> const& other)
        {
            for (std::size_t i = 0; i < N; ++i)
                data_[i] = other[i];
        }

        template <typename Other>
        requires requires(T& target, Other const& source) { target = source; }
        constexpr Vector& operator=(Vector<N, Other> const& other)
        {
            for (std::size_t i = 0; i < N; ++i)
                data_[i] = other[i];

            return *this;
        }

        static constexpr Vector all(T const& value)
        {
            Vector vector;
            std::ranges::fill(vector.data_, value);
            return vector;
        }

        static constexpr Vector unit(Axis axis) requires std::constructible_from<T, int>
        {
            Vector vector{};
            vector[axis] = T{ 1 };
            return vector;
        }
        static constexpr Vector unit_x() requires(N >= 1) { return unit(Axis::x); }
        static constexpr Vector unit_y() requires(N >= 2) { return unit(Axis::y); }
        static constexpr Vector unit_z() requires(N >= 3) { return unit(Axis::z); }
        static constexpr Vector unit_w() requires(N >= 4) { return unit(Axis::w); }

        template <typename U>
        requires requires(T a, U b) { { a == b } -> std::convertible_to<bool>; }
        constexpr bool operator==(Vector<N, U> const& other) const
        {
            for (std::size_t i{}; i < N; ++i)
                if (not (data_[i] == other[i]))
                    return false;
            return true;
        }

        template <typename U>
        requires requires(T a, U b) { a <=> b; }
        constexpr auto operator<=>(Vector<N, U> const& other) const
        {
            using Result = decltype(T{} <=> U{});
            for (std::size_t i{}; i < N; ++i)
                if (auto comparison = data_[i] <=> other[i]; comparison != 0)
                    return comparison;
            return Result::equivalent;
        }

        constexpr T& x() requires(N >= 1) { return data_[0]; }
        constexpr T& y() requires(N >= 2) { return data_[1]; }
        constexpr T& z() requires(N >= 3) { return data_[2]; }
        constexpr T& w() requires(N >= 4) { return data_[3]; }

        constexpr T const& x() const requires(N >= 1) { return data_[0]; }
        constexpr T const& y() const requires(N >= 2) { return data_[1]; }
        constexpr T const& z() const requires(N >= 3) { return data_[2]; }
        constexpr T const& w() const requires(N >= 4) { return data_[3]; }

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

        constexpr T& operator[](std::size_t i) { return data_[i]; }
        constexpr T const& operator[](std::size_t i) const { return data_[i]; }

        constexpr T& operator[](Axis axis) { return data_[axis_index(axis)]; }
        constexpr T const& operator[](Axis axis) const { return data_[axis_index(axis)]; }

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
                detail::SumType<T> result{ data_[first] + data_[first + 1] };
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

        template <typename To = double>
        constexpr auto mean() const
        {
            if constexpr (detail::ScalarValued<T>)
                return this->sum() / this->size();
            else
                return this->sum() / static_cast<To>(this->size());
        }

        constexpr auto min() const { return std::ranges::min(data_); }
        constexpr auto max() const { return std::ranges::max(data_); }

        constexpr bool is_zero() const
        {
            return std::ranges::all_of(data_, [](auto const& a) { return a == T{ 0 }; });
        }

        template <auto dim>
        constexpr auto r_squared() const requires(dim >= 0 and dim <= N)
        {
            detail::SumType<decltype(square(T{}))> r_squared{};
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
        constexpr auto& normalize() requires std::floating_point<T>
        {
            const auto length{ norm() };

            if (length == T{} or not detail::finite_if_supported(length))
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

        template <typename T2>
        constexpr auto dot(Vector<N, T2> const& other) const
        {
            detail::SumType<decltype(T{} * T2{})> dot_product{};
            for (std::size_t i{}; i < N; ++i)
                dot_product += data_[i] * other[i];
            return dot_product;
        }
        template <typename T2>
        constexpr auto cross(Vector<N, T2> const& other) const requires(N == 3)
        {
            return Vector<N, decltype(T{} * T2{} - T{} * T2{})>{
                this->y() * other.z() - this->z() * other.y(),
                this->z() * other.x() - this->x() * other.z(),
                this->x() * other.y() - this->y() * other.x(),
            };
        }

        constexpr auto cartesian_product() const
        {
            Vector<math::power(N, 3), Vector<3, T>> cartesian_product{};

            std::size_t index{};
            for (auto x : data_)
                for (auto y : data_)
                    for (auto z : data_)
                        cartesian_product[index++] = { x, y, z };

            return cartesian_product;
        }

        template <typename U, typename... Tolerances>
        requires requires(T a, U b, Tolerances... tolerances) {
            detail::compare_close(a, b, tolerances...);
        }
        constexpr bool is_close(Vector<N, U> const& other, Tolerances const&... tolerances) const
        {
            for (std::size_t i{}; i < N; ++i)
                if (not detail::compare_close(data_[i], other[i], tolerances...))
                    return false;
            return true;
        }

        template <typename To>
        requires detail::ElementCastable<To, T>
        constexpr auto to() const
        {
            return transform([](T const& value) { return detail::element_cast<To>(value); });
        }

        constexpr auto values() const requires detail::ScalarValued<T>
        {
            return transform([](T const& value) { return value.value(); });
        }

        template <auto... Options>
        requires (sizeof...(Options) > 0) and requires(T const& value) {
            value.template as<Options...>();
        }
        constexpr auto to() const
        {
            return transform([](T const& value) { return value.template as<Options...>(); });
        }

        template <typename Operation>
        constexpr auto transform(Operation operation) const
        {
            using Result = std::remove_cvref_t<std::invoke_result_t<Operation&, T const&>>;
            Vector<N, Result> result;
            for (std::size_t i{}; i < N; ++i)
                result[i] = std::invoke(operation, data_[i]);
            return result;
        }

        template <typename U, typename Operation>
        constexpr auto transform(Vector<N, U> const& other, Operation operation) const
        {
            using Result = std::remove_cvref_t<std::invoke_result_t<Operation&, T const&, U const&>>;
            Vector<N, Result> result;
            for (std::size_t i{}; i < N; ++i)
                result[i] = std::invoke(operation, data_[i], other[i]);
            return result;
        }

        constexpr auto deref() const requires requires(T const& value) { *value; }
        {
            using Result = std::decay_t<decltype(*data_[0])>;
            Vector<N, Result> dereferenced;
            for (std::size_t i{}; i < N; ++i)
                dereferenced[i] = *data_[i];
            return dereferenced;
        }

        template <typename U>
        requires requires(T& a, U const& b) { a += b; }
        constexpr auto& operator+=(Vector<N, U> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] += other[i];
            return *this;
        }

        template <typename U>
        requires requires(T& a, U const& b) { a -= b; }
        constexpr auto& operator-=(Vector<N, U> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] -= other[i];
            return *this;
        }

        template <typename U>
        requires requires(T& a, U const& b) { a += b; }
        constexpr auto& operator+=(U const& other)
        {
            for (auto& value : data_)
                value += other;
            return *this;
        }

        template <typename U>
        requires requires(T& a, U const& b) { a -= b; }
        constexpr auto& operator-=(U const& other)
        {
            for (auto& value : data_)
                value -= other;
            return *this;
        }

        template <typename U>
        requires requires(T& a, U const& b) { a *= b; }
        constexpr auto& operator*=(U const& other)
        {
            for (auto& value : data_)
                value *= other;
            return *this;
        }

        template <typename U>
        requires requires(T& a, U const& b) { a /= b; }
        constexpr auto& operator/=(U const& other)
        {
            for (auto& value : data_)
                value /= other;
            return *this;
        }

        template <typename U>
        requires requires(T& a, U const& b) { a *= b; }
        constexpr auto& operator*=(Vector<N, U> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] *= other[i];
            return *this;
        }

        template <typename U>
        requires requires(T& a, U const& b) { a /= b; }
        constexpr auto& operator/=(Vector<N, U> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] /= other[i];
            return *this;
        }

        template <typename U>
        requires requires(T a, U b) { a + b; }
        constexpr auto operator+(Vector<N, U> const& other) const
        {
            return transform(other, std::plus{});
        }

        template <typename U>
        requires requires(T a, U b) { a - b; }
        constexpr auto operator-(Vector<N, U> const& other) const
        {
            return transform(other, std::minus{});
        }

        template <typename U>
        requires requires(T a, U b) { a + b; }
        constexpr auto operator+(U const& other) const
        {
            return transform([&](T const& value) { return value + other; });
        }

        template <typename U>
        requires requires(T a, U b) { a - b; }
        constexpr auto operator-(U const& other) const
        {
            return transform([&](T const& value) { return value - other; });
        }

        template <typename T2>
        requires (not requires { typename T2::Data; }) and requires(T a, T2 b) { a * b; }
        constexpr auto operator*(T2 other) const
        {
            Vector<N, decltype(T{} * T2{})> product;
            for (std::size_t i{}; i < N; ++i)
                product[i] = data_[i] * other;
            return product;
        }
        template <typename T2>
        requires (not requires { typename T2::Data; }) and requires(T a, T2 b) { a / b; }
        constexpr auto operator/(T2 other) const
        {
            Vector<N, decltype(T{} / T2{})> quotient;
            for (std::size_t i{}; i < N; ++i)
                quotient[i] = data_[i] / other;
            return quotient;
        }

        template <typename T2>
        constexpr auto operator*(Vector<N, T2> const& other) const
        {
            Vector<N, decltype(T{} * T2{})> product;
            for (std::size_t i{}; i < N; ++i)
                product[i] = data_[i] * other[i];
            return product;
        }
        template <typename T2>
        constexpr auto operator/(Vector<N, T2> const& other) const
        {
            Vector<N, decltype(T{} / T2{})> quotient;
            for (std::size_t i{}; i < N; ++i)
                quotient[i] = data_[i] / other[i];
            return quotient;
        }

        template <typename U>
        requires (not requires { typename U::Data; }) and requires(U a, T b) { a * b; }
        friend constexpr auto operator*(U const& left, Vector const& right)
        {
            return right.transform([&](T const& value) { return left * value; });
        }

        constexpr auto operator-() const
        {
            return transform([](T const& value) { return -value; });
        }

        inline friend constexpr auto abs(Vector const& vector)
        {
            return vector.transform([](T const& value) {
                using std::abs;
                if constexpr (std::unsigned_integral<T>) return value;
                else return abs(value);
            });
        }

        inline friend constexpr auto floor(Vector const& vector)
        {
            return vector.transform([](T const& value) {
                using std::floor;
                return floor(value);
            });
        }

        inline friend constexpr auto ceil(Vector const& vector)
        {
            return vector.transform([](T const& value) {
                using std::ceil;
                return ceil(value);
            });
        }

        inline friend constexpr auto round(Vector const& vector)
        {
            return vector.transform([](T const& value) {
                using std::round;
                return round(value);
            });
        }
    };

    template <typename... Ts>
    Vector(Ts... ts) -> Vector<sizeof...(ts), std::common_type_t<Ts...>>;
}

template <std::size_t N, typename T, class Char>
struct std::formatter<math::Vector<N, T>, Char> : std::formatter<T, Char>
{
    using Base = std::formatter<T, Char>;
    using Vector = math::Vector<N, T>;

    template <class FormatContext>
    auto format(Vector const& vector, FormatContext& context) const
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
