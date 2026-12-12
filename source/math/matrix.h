#pragma once
#include <cmath>
#include <concepts>
#include <cstddef>
#include <format>
#include <functional>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include "vector.h"

#include <ranges>

namespace math
{
    // Row major data storage
    template <std::size_t N, std::size_t M = N, typename Scalar_ = double>
    requires(N >= 1 and M >= 1)
    class Matrix
    {
    public:
        using Row = Vector<M, Scalar_>;
        using Column = Vector<N, Scalar_>;
        using Data = Vector<N, Row>;

    protected:
        Data data_;

    public:
        constexpr Matrix() = default;

        explicit constexpr Matrix(Data const& data) : data_{ data } { }

        template <typename... Rows_>
        requires(sizeof...(Rows_) == N and (std::same_as<std::remove_cvref_t<Rows_>, Row> and ...))
        constexpr Matrix(Rows_&&... rows) : data_{ std::forward<Rows_>(rows)... }
        { }

        template <typename... Values_>
        requires(sizeof...(Values_) == N and (std::constructible_from<Scalar_, Values_ const&> and ...))
        constexpr Matrix(RawVector<Values_, M>... rows)
            : data_{ Row{ rows, std::make_index_sequence<M>() }... }
        { }

        template <typename Other_>
        requires std::convertible_to<Other_ const&, Scalar_>
        constexpr Matrix(Matrix<N, M, Other_> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] = other[i];
        }

        static constexpr Matrix all(Scalar_ value) { return Matrix{ Data::all(Row::all(value)) }; }
        static constexpr Matrix identity() requires(N == M)
        {
            Matrix matrix;
            for (std::size_t i{}; i < N; ++i)
                matrix[i][i] = Scalar_{ 1 };
            return matrix;
        }

        // Angle in radians; positive rotation follows the right-hand rule for column vectors.
        static constexpr Matrix rotation(Axis axis, Scalar_ angle)
            requires(N == 3 and M == 3 and std::floating_point<Scalar_>)
        {
            const auto c{ std::cos(angle) };
            const auto s{ std::sin(angle) };

            switch (axis)
            {
                case Axis::x: return { Row{ 1, 0, 0 }, Row{ 0, c, -s }, Row{ 0, s, c } };
                case Axis::y: return { Row{ c, 0, s }, Row{ 0, 1, 0 }, Row{ -s, 0, c } };
                case Axis::z: return { Row{ c, -s, 0 }, Row{ s, c, 0 }, Row{ 0, 0, 1 } };
                default: throw std::invalid_argument{ "Invalid rotation axis." };
            }
        }

        constexpr Row& x() requires(N >= 1) { return data_[0]; }
        constexpr Row& y() requires(N >= 2) { return data_[1]; }
        constexpr Row& z() requires(N >= 3) { return data_[2]; }
        constexpr Row& w() requires(N >= 4) { return data_[3]; }

        constexpr Row const& x() const requires(N >= 1) { return data_[0]; }
        constexpr Row const& y() const requires(N >= 2) { return data_[1]; }
        constexpr Row const& z() const requires(N >= 3) { return data_[2]; }
        constexpr Row const& w() const requires(N >= 4) { return data_[3]; }

        constexpr Row& operator[](Axis axis) { return data_[axis]; }
        constexpr Row const& operator[](Axis axis) const { return data_[axis]; }

        constexpr Row& operator[](std::size_t i) noexcept { return data_[i]; }
        constexpr Row const& operator[](std::size_t i) const noexcept { return data_[i]; }

        constexpr Data& data() noexcept { return data_; }
        constexpr Data const& data() const noexcept { return data_; }

        constexpr auto begin() noexcept { return data_.begin(); }
        constexpr auto end() noexcept { return data_.end(); }

        constexpr auto begin() const noexcept { return data_.begin(); }
        constexpr auto end() const noexcept { return data_.end(); }
        constexpr std::size_t size() const noexcept { return N; }

        [[nodiscard]] static constexpr std::size_t elements() noexcept { return N * M; }

        template <typename To_>
        requires detail::IsElementCastable<To_, Scalar_>
        constexpr auto to() const
        {
            return transform_rows([](Row const& row) { return row.template to<To_>(); });
        }

        constexpr auto values() const requires detail::IsScalarValued<Scalar_>
        {
            return transform_rows([](Row const& row) { return row.values(); });
        }

        template <auto... options>
        requires (sizeof...(options) > 0) and requires(Scalar_ const& value) {
            value.template as<options...>();
        }
        constexpr auto to() const
        {
            using Result = decltype(Scalar_{}.template as<options...>());
            Matrix<N, M, Result> result;
            for (std::size_t i{}; i < N; ++i)
                result[i] = data_[i].template to<options...>();
            return result;
        }

        template <typename Operation_>
        constexpr auto transform_rows(Operation_ operation) const
        {
            using ResultRow = std::remove_cvref_t<std::invoke_result_t<Operation_&, Row const&>>;
            Matrix<N, M, typename ResultRow::Type> result;
            for (std::size_t i{}; i < N; ++i)
                result[i] = std::invoke(operation, data_[i]);
            return result;
        }

        template <typename OtherScalar_, typename Operation_>
        constexpr auto transform_rows(Matrix<N, M, OtherScalar_> const& other, Operation_ operation) const
        {
            using ResultRow = std::remove_cvref_t<std::invoke_result_t<
                Operation_&, Row const&, Vector<M, OtherScalar_> const&>>;
            Matrix<N, M, typename ResultRow::Type> result;
            for (std::size_t i{}; i < N; ++i)
                result[i] = std::invoke(operation, data_[i], other[i]);
            return result;
        }

        constexpr auto sum_rows() const
        {
            Vector<N, decltype(Row{}.sum())> sum;
            for (std::size_t i{}; i < N; ++i)
                sum[i] = row(i).sum();
            return sum;
        }
        constexpr auto sum_columns() const
        {
            Vector<M, decltype(Column{}.sum())> sum;
            for (std::size_t i{}; i < M; ++i)
                sum[i] = column(i).sum();
            return sum;
        }

        constexpr auto products() const
        {
            using Product = decltype(data_[0].product());
            Vector<N, Product> products;
            for (std::size_t i{}; i < N; ++i)
                products[i] = data_[i].product();
            return products;
        }
        template <typename To_ = double>
        constexpr auto means() const
        {
            using Mean = decltype(data_[0].template mean<To_>());
            Vector<N, Mean> means;
            for (std::size_t i{}; i < N; ++i)
                means[i] = data_[i].template mean<To_>();
            return means;
        }
        constexpr auto norms() const
        {
            using Norm = decltype(data_[0].norm());
            Vector<N, Norm> norms;
            for (std::size_t i{}; i < N; ++i)
                norms[i] = data_[i].norm();
            return norms;
        }

        constexpr auto normalized_rows() const
        {
            using NormalizedRow = decltype(data_[0].normalized());
            Matrix<N, M, typename NormalizedRow::Type> normalized;
            for (std::size_t i{}; i < N; ++i)
                normalized[i] = data_[i].normalized();
            return normalized;
        }

        constexpr auto min() const
        {
            return std::ranges::min(data_.data() | std::views::transform(&Row::min));
        }
        constexpr auto max() const
        {
            return std::ranges::max(data_.data() | std::views::transform(&Row::max));
        }

        constexpr auto column(std::size_t j) const
        {
            if (j >= M)
                throw std::out_of_range{ "Invalid matrix column." };
            Column column;
            for (std::size_t i{}; i < N; ++i)
                column[i] = data_[i][j];
            return column;
        }
        constexpr auto& row(std::size_t i) const
        {
            if (i >= N)
                throw std::out_of_range{ "Invalid matrix row." };
            return data_[i];
        }

        constexpr auto trace() const requires(N == M)
        {
            detail::Sum<Scalar_> trace{};
            for (std::size_t i{}; i < N; ++i)
                trace += data_[i][i];
            return trace;
        }

        constexpr auto remove_row(std::size_t row) const requires(N > 1)
        {
            if (row >= N)
                throw std::out_of_range{ "Invalid matrix row." };

            Matrix<N - 1, M, Scalar_> sub_matrix;
            for (std::size_t i{}, target{}; i < N; ++i)
                if (i != row)
                    sub_matrix[target++] = data_[i];
            return sub_matrix;
        }
        constexpr auto remove_column(std::size_t column) const requires(M > 1)
        {
            if (column >= M)
                throw std::out_of_range{ "Invalid matrix column." };

            Matrix<N, M - 1, Scalar_> sub_matrix;
            for (std::size_t i{}; i < N; ++i)
                for (std::size_t j{}, target{}; j < M; ++j)
                    if (j != column)
                        sub_matrix[i][target++] = data_[i][j];
            return sub_matrix;
        }

        constexpr auto& transpose() requires(N == M)
        {
            for (std::size_t i{}; i < N; ++i)
                for (std::size_t j{ i + 1 }; j < M; ++j)
                    std::swap(data_[i][j], data_[j][i]);
            return *this;
        }
        constexpr auto transposed() const requires(N == M)
        {
            auto transposed{ *this };
            transposed.transpose();
            return transposed;
        }
        constexpr auto transposed() const requires(N != M)
        {
            Matrix<M, N, Scalar_> transposed;
            for (std::size_t i{}; i < N; ++i)
                for (std::size_t j{}; j < M; ++j)
                    transposed[j][i] = data_[i][j];
            return transposed;
        }

        constexpr auto determinant() const requires(N == M)
        {
            if constexpr (N == 1)
                return data_[0][0];
            else if constexpr (N == 2)
                return data_[0][0] * data_[1][1] - data_[0][1] * data_[1][0];
            else if constexpr (N == 3)
            {
                return data_[0][0] * (data_[1][1] * data_[2][2] - data_[1][2] * data_[2][1]) +
                       data_[0][1] * (data_[1][2] * data_[2][0] - data_[1][0] * data_[2][2]) +
                       data_[0][2] * (data_[1][0] * data_[2][1] - data_[1][1] * data_[2][0]);
            }
            else
            {
                auto sign = [](auto j) {
                    return j % 2 == 0 ? 1 : -1;
                };
                auto bottom{ this->remove_row(0) };
                using Term = decltype(1 * Scalar_{} * bottom.remove_column(0).determinant());
                detail::Sum<Term> determinant{};
                for (std::size_t j{}; j < M; ++j)
                    determinant += sign(j) * data_[0][j] * bottom.remove_column(j).determinant();
                return determinant;
            }
        }

        constexpr auto transpose_invert() const requires(N == M and N <= 3)
        {
            const auto determinant{ this->determinant() };
            if (determinant == decltype(determinant){} or not detail::finite_if_supported(determinant))
                throw std::domain_error{ "Matrix determinant is zero or nonfinite." };

            const auto inv_determinant{ 1.0 / determinant };

            if constexpr (N == 1)
            {
                Matrix<N, M, std::remove_cvref_t<decltype(inv_determinant)>> inverse;
                inverse[0][0] = inv_determinant;
                return inverse;
            }
            else if constexpr (N == 2)
            {
                using Result = decltype(-Scalar_{} * inv_determinant + Scalar_{} * inv_determinant);
                Matrix<N, M, Result> inverse;
                inverse[0][0] = data_[1][1] * inv_determinant;
                inverse[0][1] = -data_[1][0] * inv_determinant;
                inverse[1][0] = -data_[0][1] * inv_determinant;
                inverse[1][1] = data_[0][0] * inv_determinant;
                return inverse;
            }
            else
            {
                using Result = typename decltype(data_[1].cross(data_[2]) * inv_determinant)::Type;
                Matrix<N, M, Result> inverse;
                inverse[0] = data_[1].cross(data_[2]) * inv_determinant;
                inverse[1] = data_[2].cross(data_[0]) * inv_determinant;
                inverse[2] = data_[0].cross(data_[1]) * inv_determinant;
                return inverse;
            }
        }
        constexpr auto inverse() const requires(N == M and N <= 3)
        {
            return this->transposed().transpose_invert();
        }

        constexpr bool is_lower_triangular() const requires(N == M)
        {
            for (std::size_t i{}; i < N; ++i)
                for (std::size_t j{ i + 1 }; j < M; ++j)
                    if (data_[i][j] != Scalar_{})
                        return false;
            return true;
        }
        constexpr bool is_upper_triangular() const requires(N == M)
        {
            for (std::size_t i{}; i < N; ++i)
                for (std::size_t j{}; j < i; ++j)
                    if (data_[i][j] != Scalar_{})
                        return false;
            return true;
        }
        constexpr bool is_diagonal() const requires(N == M)
        {
            return is_lower_triangular() and is_upper_triangular();
        }
        constexpr bool is_symmetric() const requires(N == M) { return *this == transposed(); }
        constexpr bool is_skew_symmetric() const requires(N == M) { return *this == -transposed(); }
        constexpr bool is_invertible() const requires(N == M)
        {
            const auto determinant{ this->determinant() };
            return determinant != decltype(determinant){} and detail::finite_if_supported(determinant);
        }

        template <std::size_t O, typename OtherScalar_>
        constexpr auto dot(Matrix<M, O, OtherScalar_> const& other) const
        {
            Matrix<N, O, detail::Sum<decltype(Scalar_{} * OtherScalar_{})>> dot_product{};
            for (std::size_t i{}; i < N; ++i)
                for (std::size_t j{}; j < M; ++j)
                    for (std::size_t k{}; k < O; k++)
                        dot_product[i][k] += data_[i][j] * other[j][k];
            return dot_product;
        }

        template <typename OtherScalar_>
        constexpr auto dot(Vector<M, OtherScalar_> const& other) const
        {
            Vector<N, detail::Sum<decltype(Scalar_{} * OtherScalar_{})>> dot_product;
            for (std::size_t i{}; i < N; ++i)
                dot_product[i] = data_[i].dot(other);
            return dot_product;
        }

        template <typename OtherScalar_>
        constexpr auto transpose_dot(Vector<N, OtherScalar_> const& other) const
        {
            Vector<M, detail::Sum<decltype(Scalar_{} * OtherScalar_{})>> dot_product;
            for (std::size_t j{}; j < M; ++j)
                for (std::size_t i{}; i < N; ++i)
                    dot_product[j] += data_[i][j] * other[i];
            return dot_product;
        }

        template <typename OtherScalar_, typename... Tolerances_>
        requires requires(Row a, Vector<M, OtherScalar_> b, Tolerances_... tolerances) {
            a.is_close(b, tolerances...);
        }
        constexpr bool is_close(Matrix<N, M, OtherScalar_> const& other, Tolerances_ const&... tolerances) const
        {
            for (std::size_t i{}; i < N; ++i)
                if (not data_[i].is_close(other[i], tolerances...))
                    return false;
            return true;
        }

        template <typename OtherScalar_>
        requires requires(Row& row, OtherScalar_ const& other) { row += other; }
        constexpr auto& operator+=(OtherScalar_ const& other)
        {
            for (auto& row : data_)
                row += other;
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Row& row, OtherScalar_ const& other) { row -= other; }
        constexpr auto& operator-=(OtherScalar_ const& other)
        {
            for (auto& row : data_)
                row -= other;
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a += b; }
        constexpr auto& operator+=(Matrix<N, M, OtherScalar_> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] += other[i];
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a -= b; }
        constexpr auto& operator-=(Matrix<N, M, OtherScalar_> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] -= other[i];
            return *this;
        }

        template <typename OtherScalar_>
        requires (not requires { typename OtherScalar_::Data; }) and requires(Scalar_& a, OtherScalar_ const& b) { a *= b; }
        constexpr auto& operator*=(OtherScalar_ const& other)
        {
            for (auto& row : data_)
                row *= other;
            return *this;
        }

        template <typename OtherScalar_>
        requires (not requires { typename OtherScalar_::Data; }) and requires(Scalar_& a, OtherScalar_ const& b) { a /= b; }
        constexpr auto& operator/=(OtherScalar_ const& other)
        {
            for (auto& row : data_)
                row /= other;
            return *this;
        }

        template <typename OtherScalar_>
        requires (not requires { typename OtherScalar_::Data; }) and requires(Scalar_ a, OtherScalar_ b) { a * b; }
        constexpr auto operator*(OtherScalar_ other) const
        {
            Matrix<N, M, decltype(Scalar_{} * OtherScalar_{})> product;
            for (std::size_t i{}; i < N; ++i)
                product[i] = data_[i] * other;
            return product;
        }
        template <typename OtherScalar_>
        requires (not requires { typename OtherScalar_::Data; }) and requires(Scalar_ a, OtherScalar_ b) { a / b; }
        constexpr auto operator/(OtherScalar_ other) const
        {
            Matrix<N, M, decltype(Scalar_{} / OtherScalar_{})> quotient;
            for (std::size_t i{}; i < N; ++i)
                quotient[i] = data_[i] / other;
            return quotient;
        }

        template <typename OtherScalar_>
        constexpr auto operator*(Vector<N, OtherScalar_> const& other) const
        {
            Matrix<N, M, decltype(Scalar_{} * OtherScalar_{})> product;
            for (std::size_t i{}; i < N; ++i)
                product[i] = data_[i] * other[i];
            return product;
        }

        template <typename OtherScalar_>
        constexpr auto operator/(Vector<N, OtherScalar_> const& other) const
        {
            Matrix<N, M, decltype(Scalar_{} / OtherScalar_{})> quotient;
            for (std::size_t i{}; i < N; ++i)
                quotient[i] = data_[i] / other[i];
            return quotient;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a *= b; }
        constexpr Matrix& operator*=(Vector<N, OtherScalar_> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] *= other[i];
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a /= b; }
        constexpr Matrix& operator/=(Vector<N, OtherScalar_> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] /= other[i];
            return *this;
        }

        template <typename OtherScalar_>
        constexpr auto operator*(Matrix<N, M, OtherScalar_> const& other) const
        {
            Matrix<N, M, decltype(Scalar_{} * OtherScalar_{})> product;
            for (std::size_t i{}; i < N; ++i)
                product[i] = data_[i] * other[i];
            return product;
        }

        template <typename OtherScalar_>
        constexpr auto operator/(Matrix<N, M, OtherScalar_> const& other) const
        {
            Matrix<N, M, decltype(Scalar_{} / OtherScalar_{})> quotient;
            for (std::size_t i{}; i < N; ++i)
                quotient[i] = data_[i] / other[i];
            return quotient;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a *= b; }
        constexpr Matrix& operator*=(Matrix<N, M, OtherScalar_> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] *= other[i];
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_& a, OtherScalar_ const& b) { a /= b; }
        constexpr Matrix& operator/=(Matrix<N, M, OtherScalar_> const& other)
        {
            for (std::size_t i{}; i < N; ++i)
                data_[i] /= other[i];
            return *this;
        }

        template <typename OtherScalar_>
        requires requires(Scalar_ a, OtherScalar_ b) { a + b; }
        constexpr auto operator+(Matrix<N, M, OtherScalar_> const& other) const
        {
            return transform_rows(other, std::plus{});
        }

        template <typename OtherScalar_>
        requires requires(Scalar_ a, OtherScalar_ b) { a - b; }
        constexpr auto operator-(Matrix<N, M, OtherScalar_> const& other) const
        {
            return transform_rows(other, std::minus{});
        }

        template <typename OtherScalar_>
        requires requires(Row row, OtherScalar_ const& b) { row + b; }
        constexpr auto operator+(OtherScalar_ const& other) const
        {
            return transform_rows([&](Row const& row) { return row + other; });
        }

        template <typename OtherScalar_>
        requires requires(Row row, OtherScalar_ const& b) { row - b; }
        constexpr auto operator-(OtherScalar_ const& other) const
        {
            return transform_rows([&](Row const& row) { return row - other; });
        }

        template <typename OtherScalar_>
        requires (not requires { typename OtherScalar_::Data; }) and requires(OtherScalar_ a, Scalar_ b) { a * b; }
        friend constexpr auto operator*(OtherScalar_ const& left, Matrix const& right)
        {
            return right.transform_rows([&](Row const& row) { return left * row; });
        }

        constexpr auto operator-() const
        {
            return transform_rows([](Row const& row) { return -row; });
        }

        template <typename OtherScalar_>
        requires requires(Scalar_ a, OtherScalar_ b) { { a == b } -> std::convertible_to<bool>; }
        constexpr bool operator==(Matrix<N, M, OtherScalar_> const& other) const
        {
            for (std::size_t i{}; i < N; ++i)
                if (not (data_[i] == other[i]))
                    return false;
            return true;
        }

        inline friend constexpr auto abs(Matrix const& matrix)
        {
            return matrix.transform_rows([](Row const& row) { return abs(row); });
        }

        inline friend constexpr auto floor(Matrix const& matrix)
        {
            return matrix.transform_rows([](Row const& row) { return floor(row); });
        }

        inline friend constexpr auto ceil(Matrix const& matrix)
        {
            return matrix.transform_rows([](Row const& row) { return ceil(row); });
        }

        inline friend constexpr auto round(Matrix const& matrix)
        {
            return matrix.transform_rows([](Row const& row) { return round(row); });
        }

        static constexpr Matrix look_at(Row new_up, Row reference_up = Row::unit_z())
            requires(N == 3 and M == 3 and std::floating_point<Scalar_>)
        {
            new_up.normalize();
            reference_up.normalize();

            auto new_x{ reference_up.cross(new_up) };

            if (new_x.norm_squared() <= std::numeric_limits<Scalar_>::epsilon())
            {
                using std::abs;

                const auto x{ abs(new_up.x()) };
                const auto y{ abs(new_up.y()) };
                const auto z{ abs(new_up.z()) };

                const auto fallback_x{ x <= y and x <= z ? Row::unit_x()
                                       : y <= z          ? Row::unit_y()
                                                         : Row::unit_z() };

                new_x = fallback_x - new_up * fallback_x.dot(new_up);
            }

            new_x.normalize();
            auto new_y{ new_up.cross(new_x).normalized() };

            return { new_x, new_y, new_up };
        }
    };

    template <typename... Rows_, std::size_t columns>
    Matrix(RawVector<Rows_, columns>...)
        -> Matrix<sizeof...(Rows_), columns, std::common_type_t<Rows_...>>;
}

template <std::size_t N, std::size_t M, typename Scalar_, class Char_>
struct std::formatter<math::Matrix<N, M, Scalar_>, Char_>
    : std::formatter<typename math::Matrix<N, M, Scalar_>::Row, Char_>
{
    using Matrix = math::Matrix<N, M, Scalar_>;
    using RowFormatter = std::formatter<typename Matrix::Row, Char_>;

    template <class FormatContext_>
    auto format(Matrix const& matrix, FormatContext_& context) const
    {
        auto out{ std::format_to(context.out(), "[") };

        context.advance_to(out);
        out = RowFormatter::format(matrix[0], context);

        for (std::size_t i{ 1 }; i < N; ++i)
        {
            out = std::format_to(out, "\n ");
            context.advance_to(out);
            out = RowFormatter::format(matrix[i], context);
        }

        return std::format_to(out, "]");
    }
};
