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

qt_add_library(bandido_ui STATIC
    src/ui/card_art.cpp src/ui/card_art.h
    src/ui/board_view.cpp src/ui/board_view.h
    src/ui/main_window.cpp src/ui/main_window.h
    src/ui/main_window_layout.cpp src/ui/main_window_motion.cpp src/ui/main_window_menu.cpp
    src/ui/table_widgets.cpp src/ui/table_widgets.h
    src/ui/card_motion.cpp src/ui/card_motion.h
    src/ui/rules_dialog.cpp src/ui/rules_dialog.h
    src/ui/visual_style.cpp src/ui/visual_style.h
    src/ui/scene_effects.cpp src/ui/scene_effects.h
    src/ui/menu_ambience.cpp src/ui/menu_ambience.h
    src/ui/menu_interactions.cpp src/ui/menu_interactions.h
    src/ui/embedded_dialog.cpp src/ui/embedded_dialog.h
    src/ui/main_window_bandida.cpp
)
target_link_libraries(bandido_ui PUBLIC bandido_core Qt6::Widgets)
target_compile_definitions(bandido_ui PRIVATE
    BANDIDO_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)

qt_add_resources(bandido_ui "table_art" PREFIX "/bandido" BASE assets
    FILES assets/fonts/ZCOOLKuaiLe-Regular.ttf assets/ui/app_icon.png
          assets/ui/title_v4.png assets/ui/button_frame_v5.png assets/ui/embedded_panel_v6.png)
qt_add_executable(bandido WIN32 src/main.cpp)
if(WIN32)
    target_sources(bandido PRIVATE assets/ui/app_icon.rc)
endif()
target_link_libraries(bandido PRIVATE bandido_ui)

qt_add_executable(bandido_core_tests tests/core_tests.cpp)
target_link_libraries(bandido_core_tests PRIVATE bandido_core Qt6::Test)

enable_testing()
add_test(NAME bandido_rules COMMAND bandido_core_tests)
