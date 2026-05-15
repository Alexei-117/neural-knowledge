find_package(glfw3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)

add_library(neural_knowledge_viz STATIC
    app.cpp
    camera.cpp
    color_ramp.cpp
    panels.cpp
    renderer.cpp
    shader.cpp
    sim_bridge.cpp
)

target_include_directories(neural_knowledge_viz PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(neural_knowledge_viz
    PUBLIC
        nk_public_headers
        neural_knowledge_core
        neural_knowledge_io
    PRIVATE
        glfw
        glad::glad
        imgui::imgui
)

nk_set_warnings(neural_knowledge_viz)
nk_apply_options(neural_knowledge_viz)
