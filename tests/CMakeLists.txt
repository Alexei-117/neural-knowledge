find_package(Catch2 3 CONFIG REQUIRED)

include(Catch)

set(NK_TEST_SOURCES
    test_handle.cpp
    test_arena.cpp
    test_rng.cpp
    test_input_bus.cpp
    test_propagation.cpp
    test_plasticity.cpp
    test_determinism.cpp
    test_knowledge_formation.cpp
)

add_executable(nk_tests ${NK_TEST_SOURCES})
target_link_libraries(nk_tests PRIVATE
    neural_knowledge_core
    Catch2::Catch2WithMain
)
nk_set_warnings(nk_tests)
nk_apply_options(nk_tests)

catch_discover_tests(nk_tests)
