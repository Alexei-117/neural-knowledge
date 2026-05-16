find_package(unofficial-nativefiledialog CONFIG QUIET)
if(NOT unofficial-nativefiledialog_FOUND)
    find_package(nfd CONFIG REQUIRED)
    set(NFD_TARGET nfd::nfd)
else()
    set(NFD_TARGET unofficial::nativefiledialog::nfd)
endif()

find_package(nlohmann_json CONFIG REQUIRED)

add_library(neural_knowledge_io STATIC
    byte_loader.cpp
    config_loader.cpp
    file_dialog.cpp
)

target_include_directories(neural_knowledge_io PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(neural_knowledge_io
    PUBLIC  nk_public_headers
    PRIVATE ${NFD_TARGET} nlohmann_json::nlohmann_json
)

nk_set_warnings(neural_knowledge_io)
nk_apply_options(neural_knowledge_io)
