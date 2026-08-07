#pragma once

#include "core/network/dds/error.hpp"

#include <concepts>
#include <type_traits>

namespace core::network::dds
{

template <class T> struct type_tag
{
    using type = T;
};

template <class Wire, const dds_topic_descriptor_t* Descriptor> struct static_type_adapter
{
    using wire_type = Wire;
    static constexpr const dds_topic_descriptor_t* descriptor = Descriptor;
};

namespace detail
{

template <class T> using adapter_t = decltype(dds_adapter(type_tag<T>{}));

template <class T> using wire_type_t = typename adapter_t<T>::wire_type;

template <class T>
concept MappedType = requires {
    typename wire_type_t<T>;
    { adapter_t<T>::descriptor } -> std::convertible_to<const dds_topic_descriptor_t*>;
};

template <class T>
concept DdsWritable = MappedType<T> && requires(const T& application, wire_type_t<T>& wire) {
    { to_dds(application, wire) } noexcept -> std::same_as<Result<void>>;
};

template <class T>
concept DdsReadable = MappedType<T> && requires(const wire_type_t<T>& wire, T& application) {
    { from_dds(wire, application) } noexcept -> std::same_as<Result<void>>;
};

template <MappedType T> inline constexpr const dds_topic_descriptor_t* descriptor_v = adapter_t<T>::descriptor;

} // namespace detail

template <class T>
concept DdsMapped = detail::MappedType<T>;

template <class T>
concept DdsWritable = detail::DdsWritable<T>;

template <class T>
concept DdsReadable = detail::DdsReadable<T>;

} // namespace core::network::dds
