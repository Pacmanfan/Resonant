#include "visualization/ValueBuffer.h"

#include <array>
#include <cstring>
#include <utility>

namespace resonant::visualization {

namespace {
constexpr std::array<std::pair<ScalarType, std::string_view>, 6> kNames{{{ScalarType::Float32, "float32"},
                                                                          {ScalarType::Float64, "float64"},
                                                                          {ScalarType::ComplexFloat32, "complex64"},
                                                                          {ScalarType::ComplexFloat64, "complex128"},
                                                                          {ScalarType::UInt8, "uint8"},
                                                                          {ScalarType::Int32, "int32"}}};

template <typename T>
T load(const void* p)
{
    T v;
    std::memcpy(&v, p, sizeof(T));
    return v;
}
}  // namespace

std::string_view toString(ScalarType type)
{
    for (const auto& [t, name] : kNames)
        if (t == type)
            return name;
    return "float64";
}

std::optional<ScalarType> scalarTypeFromString(std::string_view text)
{
    for (const auto& [t, name] : kNames)
        if (name == text)
            return t;
    return std::nullopt;
}

bool isComplex(ScalarType type)
{
    return type == ScalarType::ComplexFloat32 || type == ScalarType::ComplexFloat64;
}

std::size_t sizeOf(ScalarType type)
{
    switch (type) {
    case ScalarType::Float32: return sizeof(float);
    case ScalarType::Float64: return sizeof(double);
    case ScalarType::ComplexFloat32: return sizeof(std::complex<float>);
    case ScalarType::ComplexFloat64: return sizeof(std::complex<double>);
    case ScalarType::UInt8: return sizeof(std::uint8_t);
    case ScalarType::Int32: return sizeof(std::int32_t);
    }
    return sizeof(double);
}

ValueView::ValueView(std::shared_ptr<const void> owner, const void* data, ScalarType type, std::size_t count, std::ptrdiff_t strideBytes)
    : owner_(std::move(owner)),
      data_(data),
      type_(type),
      count_(data ? count : 0),
      stride_(strideBytes == 0 ? static_cast<std::ptrdiff_t>(sizeOf(type)) : strideBytes)
{
}

double ValueView::real(std::size_t i) const
{
    const void* p = address(i);
    switch (type_) {
    case ScalarType::Float32: return load<float>(p);
    case ScalarType::Float64: return load<double>(p);
    case ScalarType::ComplexFloat32: return load<float>(p);   // the real part comes first
    case ScalarType::ComplexFloat64: return load<double>(p);
    case ScalarType::UInt8: return load<std::uint8_t>(p);
    case ScalarType::Int32: return load<std::int32_t>(p);
    }
    return 0.0;
}

std::complex<double> ValueView::value(std::size_t i) const
{
    const void* p = address(i);
    switch (type_) {
    case ScalarType::ComplexFloat32: {
        const auto c = load<std::complex<float>>(p);
        return {c.real(), c.imag()};
    }
    case ScalarType::ComplexFloat64: return load<std::complex<double>>(p);
    default: return {real(i), 0.0};
    }
}

}  // namespace resonant::visualization
