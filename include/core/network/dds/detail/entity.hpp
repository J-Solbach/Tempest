#pragma once

#include "core/network/dds/error.hpp"
#include "core/network/dds/type_adapter.hpp"

#include <cstring>
#include <memory>

namespace core::network::dds::detail
{

class Entity
{
  public:
    Entity() = default;
    explicit Entity(dds_entity_t value) noexcept : value_(value)
    {
    }

    ~Entity()
    {
        reset();
    }

    Entity(const Entity&) = delete;
    Entity& operator=(const Entity&) = delete;

    Entity(Entity&& other) noexcept : value_(other.release())
    {
    }

    Entity& operator=(Entity&& other) noexcept
    {
        if (this != &other)
        {
            reset();
            value_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] dds_entity_t get() const noexcept
    {
        return value_;
    }
    [[nodiscard]] explicit operator bool() const noexcept
    {
        return value_ != DDS_ENTITY_NIL;
    }

    void reset() noexcept
    {
        if (value_ != DDS_ENTITY_NIL)
        {
            static_cast<void>(dds_delete(value_));
            value_ = DDS_ENTITY_NIL;
        }
    }

  private:
    [[nodiscard]] dds_entity_t release() noexcept
    {
        const auto value = value_;
        value_ = DDS_ENTITY_NIL;
        return value;
    }

    dds_entity_t value_{DDS_ENTITY_NIL};
};

struct DomainState
{
    explicit DomainState(dds_entity_t participant_value) noexcept : participant(participant_value)
    {
    }

    Entity participant;
};

template <MappedType T> class WireSample
{
  public:
    using wire_type = wire_type_t<T>;

    WireSample() = default;
    ~WireSample()
    {
        clear();
    }

    WireSample(const WireSample&) = delete;
    WireSample& operator=(const WireSample&) = delete;

    WireSample(WireSample&& other) noexcept
    {
        std::memcpy(&value_, &other.value_, sizeof(value_));
        std::memset(&other.value_, 0, sizeof(other.value_));
    }

    WireSample& operator=(WireSample&& other) noexcept
    {
        if (this != &other)
        {
            clear();
            std::memcpy(&value_, &other.value_, sizeof(value_));
            std::memset(&other.value_, 0, sizeof(other.value_));
        }
        return *this;
    }

    [[nodiscard]] wire_type& get() noexcept
    {
        return value_;
    }
    [[nodiscard]] const wire_type& get() const noexcept
    {
        return value_;
    }

    void clear() noexcept
    {
        dds_sample_free(&value_, descriptor_v<T>, DDS_FREE_CONTENTS);
        std::memset(&value_, 0, sizeof(value_));
    }

  private:
    wire_type value_{};
};

[[nodiscard]] inline Result<Entity> create_topic(const std::shared_ptr<DomainState>& state,
                                                 const dds_topic_descriptor_t* descriptor, const char* name) noexcept
{
    const auto topic = dds_create_topic(state->participant.get(), descriptor, name, nullptr, nullptr);
    if (topic < 0)
    {
        return std::unexpected(dds_error(topic, ErrorCode::entity_creation_failed));
    }
    return Entity{topic};
}

} // namespace core::network::dds::detail
