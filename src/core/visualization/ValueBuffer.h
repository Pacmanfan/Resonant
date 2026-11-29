#pragma once

// Typed, strided views of values (REQ-CHAT-20261128-012, RES-VIS-006, ADR-000248).
//
// A view reads `count` values of one scalar type that lie `stride` bytes apart, and keeps
// the memory they live in alive through a shared owner. It can wrap a solver's own storage
// without copying: a float snapshot of the full-wave solver, one component of an
// electromagnetic phasor array, the x displacements inside an interleaved dof vector or the
// xy stress inside an array of element results. A view that holds a copy says so
// (`copied()`), so a data path that duplicates a large field is visible.
//
// Values are read as double (or complex double); the stored type is kept, so the precision
// a solver stored is never widened or narrowed behind the caller's back.

#include <complex>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace resonant::visualization {

enum class ScalarType { Float32, Float64, ComplexFloat32, ComplexFloat64, UInt8, Int32 };

std::string_view toString(ScalarType type);
std::optional<ScalarType> scalarTypeFromString(std::string_view text);
bool isComplex(ScalarType type);
// Bytes of one value.
std::size_t sizeOf(ScalarType type);

template <typename T>
struct ScalarTypeOf;
template <>
struct ScalarTypeOf<float> {
    static constexpr ScalarType value = ScalarType::Float32;
};
template <>
struct ScalarTypeOf<double> {
    static constexpr ScalarType value = ScalarType::Float64;
};
template <>
struct ScalarTypeOf<std::complex<float>> {
    static constexpr ScalarType value = ScalarType::ComplexFloat32;
};
template <>
struct ScalarTypeOf<std::complex<double>> {
    static constexpr ScalarType value = ScalarType::ComplexFloat64;
};
template <>
struct ScalarTypeOf<std::uint8_t> {
    static constexpr ScalarType value = ScalarType::UInt8;
};
template <>
struct ScalarTypeOf<std::int32_t> {
    static constexpr ScalarType value = ScalarType::Int32;
};

class ValueView {
public:
    ValueView() = default;
    // Wraps memory owned elsewhere: no copy. `strideBytes` 0 means packed (the size of one value).
    ValueView(std::shared_ptr<const void> owner, const void* data, ScalarType type, std::size_t count, std::ptrdiff_t strideBytes = 0);

    template <typename T>
    static ValueView wrap(std::shared_ptr<const void> owner, const T* data, std::size_t count, std::ptrdiff_t strideBytes = sizeof(T))
    {
        return ValueView(std::move(owner), data, ScalarTypeOf<T>::value, count, strideBytes);
    }
    // Takes the values into storage of the view's own (`copied()` is then true).
    template <typename T>
    static ValueView own(std::vector<T> values)
    {
        auto storage = std::make_shared<const std::vector<T>>(std::move(values));
        ValueView view(storage, storage->data(), ScalarTypeOf<T>::value, storage->size());
        view.copied_ = true;
        return view;
    }

    bool empty() const { return data_ == nullptr || count_ == 0; }
    std::size_t size() const { return count_; }
    ScalarType type() const { return type_; }
    bool complex() const { return isComplex(type_); }
    std::ptrdiff_t stride() const { return stride_; }
    const void* data() const { return data_; }
    const std::shared_ptr<const void>& owner() const { return owner_; }
    // True when the values were copied into the view's own storage (own()), false when the
    // view reads memory that belongs to someone else (a solver's result).
    bool copied() const { return copied_; }
    // Whether value 0 is read from exactly this address.
    bool aliases(const void* memory) const { return data_ != nullptr && data_ == memory; }

    // Value i as a double: the real part of a complex value.
    double real(std::size_t i) const;
    // Value i as a complex double (imaginary part zero for a real type).
    std::complex<double> value(std::size_t i) const;
    const void* address(std::size_t i) const { return static_cast<const char*>(data_) + static_cast<std::ptrdiff_t>(i) * stride_; }

private:
    std::shared_ptr<const void> owner_;
    const void* data_ = nullptr;
    ScalarType type_ = ScalarType::Float64;
    std::size_t count_ = 0;
    std::ptrdiff_t stride_ = 0;
    bool copied_ = false;
};

}  // namespace resonant::visualization
