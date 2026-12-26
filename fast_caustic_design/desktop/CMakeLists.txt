cmake_minimum_required(VERSION 3.16)
project(CausticDesktop LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Test)
add_library(caustic_desktop_core design.cpp materials.cpp theme.cpp zemax_export.cpp window.cpp)
qt_add_resources(caustic_desktop_core zemax_builder PREFIX "/" FILES build_caustic_project.py RunCaustic.cmd)
qt_add_resources(caustic_desktop_core branding PREFIX "/" FILES assets/caustic.png assets/splash.png)
target_link_libraries(caustic_desktop_core PUBLIC Qt6::Widgets)
target_include_directories(caustic_desktop_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
add_executable(caustic_desktop main.cpp)
if(WIN32)
    enable_language(RC)
    target_sources(caustic_desktop PRIVATE caustic.rc)
endif()
target_link_libraries(caustic_desktop PRIVATE caustic_desktop_core)
add_custom_command(TARGET caustic_desktop POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:caustic_desktop>/samples"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/../data/ring.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/../data/einstein.png"
            "$<TARGET_FILE_DIR:caustic_desktop>/samples"
    COMMENT "Copying sample images beside the desktop executable")
enable_testing()
add_executable(test_design tests/test_design.cpp)
target_link_libraries(test_design PRIVATE caustic_desktop_core Qt6::Test)
add_test(NAME design COMMAND test_design)
add_executable(test_window tests/test_window.cpp)
target_link_libraries(test_window PRIVATE caustic_desktop_core Qt6::Test)
target_compile_definitions(test_window PRIVATE PROJECT_SAMPLE_RING="${CMAKE_CURRENT_SOURCE_DIR}/../data/ring.png")
add_test(NAME window COMMAND test_window)
set_tests_properties(design window PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
