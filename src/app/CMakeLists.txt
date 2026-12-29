find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 Network Svg)

set(CMAKE_AUTOMOC ON)
file(GLOB APP_SOURCES CONFIGURE_DEPENDS *.cpp *.h)
file(GLOB APP_QML CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" qml/*)
file(GLOB APP_ART CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" art/*)

add_executable(relauncher WIN32 ${APP_SOURCES})
qt_add_resources(relauncher app_resources PREFIX "/" FILES ${APP_QML} ${APP_ART})
qt_add_resources(relauncher app_fonts PREFIX "/art" BASE "${PROJECT_SOURCE_DIR}/fonts"
                 FILES "${PROJECT_SOURCE_DIR}/fonts/ArchivoBlack-Regular.ttf")
target_link_libraries(relauncher PRIVATE relauncher_core Qt6::Quick Qt6::QuickControls2
                      Qt6::Network Qt6::Svg)
target_compile_definitions(relauncher PRIVATE LAUNCHER_VERSION="${PROJECT_VERSION}")
if(MSVC)
    target_compile_options(relauncher PRIVATE /W3 /utf-8 /MP)
    set(RC_VERSION "${PROJECT_VERSION_MAJOR},${PROJECT_VERSION_MINOR},${PROJECT_VERSION_PATCH},0")
    configure_file("${PROJECT_SOURCE_DIR}/packaging/windows/relauncher.rc.in" relauncher.rc @ONLY)
    target_sources(relauncher PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/relauncher.rc"
                   "${PROJECT_SOURCE_DIR}/packaging/windows/utf8.manifest")
endif()
