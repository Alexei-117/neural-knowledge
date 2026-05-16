add_executable(neural_knowledge main.cpp)

target_link_libraries(neural_knowledge PRIVATE
    neural_knowledge_core
    neural_knowledge_io
    neural_knowledge_viz
)

nk_set_warnings(neural_knowledge)
nk_apply_options(neural_knowledge)

# Make sure data/samples and config/ are reachable when running from the build dir.
add_custom_command(TARGET neural_knowledge POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/data"
        "$<TARGET_FILE_DIR:neural_knowledge>/data"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/config"
        "$<TARGET_FILE_DIR:neural_knowledge>/config"
)
