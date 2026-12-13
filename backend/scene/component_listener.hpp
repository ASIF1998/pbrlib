#pragma once

#include "entt/entity/fwd.hpp"
#include <entt/entt.hpp>

#include <unordered_set>

namespace pbrlib::backend
{
    template<typename Component>
    class ComponentListener final
    {
        void onConstruct([[maybe_unused]] entt::registry& registry, entt::entity entity)
        {
            _destroyed.erase(entity);
            _constructed.insert(entity);
        }

        void onUpdate([[maybe_unused]] entt::registry& registry, entt::entity entity)
        {
            if (!_constructed.contains(entity))
                _updated.insert(entity);
        }

        void onDestroy([[maybe_unused]] entt::registry& registry, entt::entity entity)
        {
            if (_constructed.erase(entity) == 0)
            {
                _updated.erase(entity);
                _destroyed.insert(entity);
            }
        }

    public:
        explicit ComponentListener(entt::registry& registry) noexcept :
            _registry(registry)
        {
            _connections[0] = _registry.on_construct<Component>().template connect<&ComponentListener<Component>::onConstruct>(this);
            _connections[1] = _registry.on_construct<Component>().template connect<&ComponentListener<Component>::onUpdate>(this);
            _connections[2] = _registry.on_construct<Component>().template connect<&ComponentListener<Component>::onDestroy>(this);
        }

        ComponentListener(ComponentListener&& listener)         = delete;
        ComponentListener(const ComponentListener& listener)    = delete;

        ComponentListener& operator = (ComponentListener&& listener)        = delete;
        ComponentListener& operator = (const ComponentListener& listener)   = delete;

        [[nodiscard]] bool hasChanged() const noexcept
        {
            return !_constructed.empty() || !_updated.empty() || !_destroyed.empty();
        }

        [[nodiscard]] const auto& constructed() const noexcept
        {
            return _constructed;
        }

        [[nodiscard]] const auto& destroyed() const noexcept
        {
            return _destroyed;
        }

        [[nodiscard]] const auto& updated() const noexcept
        {
            return _updated;
        }

        void clear()
        {
            _destroyed.clear();
            _constructed.clear();
            _updated.clear();
        }

    private:
        entt::registry& _registry;

        entt::scoped_connection _connections[3];

        std::unordered_set<entt::entity> _destroyed;
        std::unordered_set<entt::entity> _constructed;
        std::unordered_set<entt::entity> _updated;
    };
}
