cmake_minimum_required(VERSION 3.22)
project(BandidoDesktop VERSION 0.6.5 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Test)
qt_standard_project_setup(REQUIRES 6.8)

qt_add_library(bandido_core STATIC
    src/core/catalog.cpp src/core/catalog.h
    src/core/board.cpp src/core/board.h
    src/core/session.cpp src/core/session.h
    src/core/session_bandida.cpp
    src/core/bandida_rules.cpp src/core/bandida_rules.h
    src/storage/save_repository.cpp src/storage/save_repository.h
)
target_include_directories(bandido_core PUBLIC src)
target_link_libraries(bandido_core PUBLIC Qt6::Core)
qt_add_resources(bandido_core "bandido_catalog"
    PREFIX "/bandido"
    BASE assets
    FILES assets/cards/catalog.json assets/cards/bandida.json
)

qt_add_executable(bandido_core_tests tests/core_tests.cpp)
target_link_libraries(bandido_core_tests PRIVATE bandido_core Qt6::Test)

enable_testing()
add_test(NAME bandido_rules COMMAND bandido_core_tests)
