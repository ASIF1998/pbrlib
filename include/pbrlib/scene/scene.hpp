#pragma once

#include <pbrlib/components.hpp>
#include <pbrlib/scene/visitor.hpp>
#include <entt/entt.hpp>

#include <list>
#include <map>
#include <functional>
#include <filesystem>

namespace pbrlib
{
    struct  InputStay;
    class   Scene;
    class   SceneItem;
    class   Engine;
}

namespace pbrlib::backend
{
    class MeshManager;
    class LightManager;
}

namespace pbrlib
{
    struct PointLightDesc final
    {
        std::string_view    name;
        math::vec3          color;
        float               intensity       = 0.0f;
        SceneItem*          ptr_root_item   = nullptr;
    };

    class SceneItem final
    {
        friend class Scene;

        explicit SceneItem (
            std::string_view    name,
            SceneItem*          ptr_parent,
            Scene*              ptr_scene
        );

        void update (
            const InputStay&    input_stay,
            float               delta_time,
            const math::mat4&   world_transform
        );

    public:
        using UpdateCallback = std::function<void (
            SceneItem&          item,
            const InputStay&    input_stay,
            float               delta_time,
            const math::mat4&   world_transform
        )>;

        SceneItem(SceneItem&& item);
        SceneItem(const SceneItem& item) = delete;

        ~SceneItem();

        SceneItem& operator = (SceneItem&& item);
        SceneItem& operator = (const SceneItem& item) = delete;

        template<typename Component, typename ...Args>
        Component& addComponent(Args... args);

        template<typename Component>
        [[nodiscard]] Component& getComponent();

        template<typename Component>
        [[nodiscard]] const Component& getComponent() const;

        template<typename Component>
        [[nodiscard]] bool hasComponent() const;

        void update(const UpdateCallback& callback);

        [[nodiscard]] SceneItem& addItem(std::string_view name);

    protected:
        entt::entity        _handle     = entt::null;
        Scene*              _ptr_scene  = nullptr;
        UpdateCallback      _update_callback;

        SceneItem* _ptr_parent = nullptr;

        std::list<SceneItem> _children;
    };

    class Scene final
    {
        friend class SceneItem;
        friend class Engine;

        void meshManager    (backend::MeshManager* ptr_mesh_manager)    noexcept;
        void lightManager   (backend::LightManager* ptr_light_manager)  noexcept;

    public:
        explicit Scene(std::string_view name);

        Scene(Scene&& scene);
        Scene(const Scene& scene) = delete;

        Scene& operator = (Scene&& scene);
        Scene& operator = (const Scene& scene) = delete;

        [[nodiscard]] std::string_view name() const;

        [[nodiscard]] SceneItem& addItem(std::string_view name);

        void import (
            Engine&                         engine,
            const std::filesystem::path&    filename,
            const math::mat4&               transform = math::mat4(1.0f)
        );

        void update(const InputStay& input_stay, float delta_time);

        SceneItem*          item(std::string_view name);
        const SceneItem*    item(std::string_view name) const;

        SceneItem& createInstance (
            std::string_view    item_name,
            std::string_view    instance_name,
            const math::mat4&   transform
        );

        void visit(SceneVisitor* ptr_visitor);

        SceneItem& addLight(const PointLightDesc& point_light_desc);

        template<typename... Components>
        [[nodiscard]] std::vector<const SceneItem*> queryComponents() const;

        template<typename... Components>
        [[nodiscard]] std::vector<SceneItem*> queryComponents();

    private:
        entt::registry              _registry;
        std::optional<SceneItem>    _root;

        std::map<std::string, SceneItem*, std::less<void>> _items;

        backend::MeshManager*   _ptr_mesh_manager   = nullptr;
        backend::LightManager*  _ptr_light_manager  = nullptr;
    };
}

#include "scene.inl"
