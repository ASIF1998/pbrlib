namespace pbrlib
{
    template<typename... Components>
    [[nodiscard]] std::vector<const SceneItem*> Scene::queryComponents() const
    {
        std::vector<const SceneItem*> items;
        for (const auto& [_, item]: _items)
        {
            if ((item->hasComponent<Components>() && ...))
                items.emplace_back(item);
        }

        return items;
    }

    template<typename... Components>
    [[nodiscard]] std::vector<SceneItem*> Scene::queryComponents()
    {
        std::vector<SceneItem*> items;
        for (const auto& [_, item]: _items)
        {
            if ((item->hasComponent<Components>() && ...))
                items.emplace_back(item);
        }

        return items;
    }
}

namespace pbrlib
{
    template<typename Component, typename ...Args>
    Component& SceneItem::addComponent(Args... args)
    {
        return _ptr_scene->_registry.emplace_or_replace<Component>(_handle, std::forward<Args>(args)...);
    }

    template<typename Component>
    Component& SceneItem::getComponent()
    {
        return _ptr_scene->_registry.get<Component>(_handle);
    }

    template<typename Component>
    const Component& SceneItem::getComponent() const
    {
        return _ptr_scene->_registry.get<Component>(_handle);
    }

    template<typename Component>
    bool SceneItem::hasComponent() const
    {
        return _ptr_scene->_registry.any_of<Component>(_handle);
    }
}
