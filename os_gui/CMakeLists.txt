cmake_minimum_required(VERSION 3.19)
project(os_gui LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

qt_standard_project_setup()

# 兼容单独打开 os_gui 的 Qt Creator 工程。
if(NOT TARGET os_core)
    add_subdirectory(../core "${CMAKE_CURRENT_BINARY_DIR}/core")
endif()


qt_add_library(os_frontend STATIC
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    frontendstate.h
    previewdata.cpp
    visualizationwidgets.h
    visualizationwidgets.cpp
    fileeditordialog.h
    fileeditordialog.cpp
    frontenddialogs.h
    frontenddialogs.cpp
)
target_compile_features(os_frontend PUBLIC cxx_std_17)
target_include_directories(os_frontend PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(os_frontend PUBLIC
        Qt::Core
        Qt::Widgets
)
# 接入层独立编译，方便逐步实现并检查 Qt 头文件。
qt_add_library(os_backend_adapter STATIC
    backend_adapter.h
    backend_adapter.cpp
)
target_link_libraries(os_backend_adapter PUBLIC os_core Qt::Core Qt::Widgets)

qt_add_executable(os_gui WIN32 MACOSX_BUNDLE main.cpp)
target_link_libraries(os_gui PRIVATE os_frontend os_backend_adapter)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(frontend_smoke tests/frontend_smoke.cpp)
    target_link_libraries(frontend_smoke PRIVATE os_frontend Qt6::Test)
    add_test(NAME frontend_smoke COMMAND frontend_smoke)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/test-fonts")
    set_tests_properties(frontend_smoke PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;QT_QPA_FONTDIR=${CMAKE_CURRENT_BINARY_DIR}/test-fonts")
endif()

install(TARGETS os_gui
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET os_gui
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
