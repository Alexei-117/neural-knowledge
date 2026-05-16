add_library(neural_knowledge_core STATIC
    arena.cpp
    input_bus.cpp
    output_bus.cpp
    propagation.cpp
    plasticity.cpp
    rng.cpp
    simulator.cpp
    snapshot_builder.cpp
)

target_include_directories(neural_knowledge_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(neural_knowledge_core PUBLIC nk_public_headers)

nk_set_warnings(neural_knowledge_core)
nk_apply_options(neural_knowledge_core)
