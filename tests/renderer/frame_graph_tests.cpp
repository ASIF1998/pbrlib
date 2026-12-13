#include "../utils.hpp"

#include <pbrlib/config.hpp>

#include <backend/renderer/frame_graph/frame_graph.hpp>
#include <backend/renderer/vulkan/device.hpp>

#include <backend/renderer/canvas.hpp>

#include <pbrlib/scene/scene.hpp>
#include <backend/scene/material_manager.hpp>
#include <backend/scene/mesh_manager.hpp>
#include <backend/scene/light_manager.hpp>

TEST(FrameGraphTests, Ctor)
{
    if constexpr (!pbrlib::testing::vk::isSupport())
        GTEST_SKIP();

    const pbrlib::Config config
    {
        .width          = 800,
        .height         = 600,
        .draw_in_window = false
    };

    ASSERT_NO_THROW(
    {
        pbrlib::Scene scene ("frame-graph-tests-ctor");

        pbrlib::backend::vk::Device device;
        device.init();

        pbrlib::backend::Canvas canvas(device, config.width, config.height);

        pbrlib::backend::MaterialManager    material_manager    (device, scene);
        pbrlib::backend::MeshManager        mesh_manager        (device);
        pbrlib::backend::LightManager       light_manager       (device);


        pbrlib::backend::FrameGraph frame_graph(device, config, canvas, material_manager, mesh_manager, light_manager);
    });
}
