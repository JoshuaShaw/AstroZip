cmake_minimum_required(VERSION 3.21.1)
project(AstroZip VERSION 1.4.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(VCPKG_TARGET_TRIPLET MATCHES "windows-static$")
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
find_package(Threads REQUIRED)
find_package(ZLIB REQUIRED)
find_package(EXPAT REQUIRED)
find_package(blake3 CONFIG REQUIRED)
find_package(zstd CONFIG REQUIRED)
find_package(cfitsio CONFIG REQUIRED)
# Configure one executable with platform-specific definitions and imported dependencies.
function(az_target target_name source_file)
    add_executable(${target_name} ${source_file})
    target_include_directories(${target_name} PRIVATE src)
    target_link_libraries(${target_name} PRIVATE
        BLAKE3::blake3
        zstd::libzstd
        CFITSIO::cfitsio
        ZLIB::ZLIB
        EXPAT::EXPAT
        Threads::Threads
    )
    if(WIN32)
        target_compile_definitions(${target_name} PRIVATE _WIN32_WINNT=0x0A00)
        target_link_libraries(${target_name} PRIVATE ws2_32)
        if(VCPKG_TARGET_TRIPLET MATCHES "windows-static$")
            target_compile_definitions(${target_name} PRIVATE XML_STATIC)
        endif()
    endif()
    if(MSVC)
        target_compile_options(${target_name} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8;/W4;/permissive->")
    else()
        target_compile_options(${target_name} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra>")
    endif()
endfunction()
option(ASTROZIP_BUILD_APPS "Build AstroZip CLI and desktop applications" ${PROJECT_IS_TOP_LEVEL})
option(ASTROZIP_BUILD_SDK "Build the embeddable codec C API" ON)
if(ASTROZIP_BUILD_SDK)
    add_subdirectory(sdk)
endif()
if(ASTROZIP_BUILD_APPS)
az_target(astrozip src/main.cpp)
az_target(az_io_probe src/io_probe.cpp)
install(TARGETS astrozip RUNTIME DESTINATION bin)
# One Qt interface is shared by Windows, macOS and Linux. Keep the old Windows
# frontend only as an explicit fallback for existing command-line-only builders.
option(BUILD_QT_GUI "Build the shared Qt 6 desktop GUI" ON)
if(WIN32)
    option(BUILD_WINDOWS_GUI "Build the Windows desktop GUI and Explorer extension" ON)
    if(NOT BUILD_WINDOWS_GUI)
        set(BUILD_QT_GUI OFF)
    endif()
endif()

function(az_qt_target target_name)
    if(MSVC)
        # The official shared Qt SDK uses /MD, independently of the /MT CLI engine.
        set_property(TARGET ${target_name} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
        target_compile_options(${target_name} PRIVATE /utf-8 /W4 /permissive-)
    else()
        target_compile_options(${target_name} PRIVATE -Wall -Wextra)
    endif()
    if(WIN32)
        target_compile_definitions(${target_name} PRIVATE UNICODE _UNICODE NOMINMAX _WIN32_WINNT=0x0A00)
    endif()
endfunction()

function(az_deploy_windows_qt target_name)
    add_custom_command(TARGET ${target_name} POST_BUILD
        COMMAND "${AZ_POWERSHELL}" -NoProfile -ExecutionPolicy Bypass
            -File "${CMAKE_CURRENT_SOURCE_DIR}/tools/deploy_qt_windows.ps1"
            -qt_bin "$<TARGET_FILE_DIR:Qt6::qmake>"
            -binary "$<TARGET_FILE:${target_name}>" -configuration "$<CONFIG>"
            -compiler "${CMAKE_CXX_COMPILER}"
        VERBATIM)
    set_property(TARGET ${target_name} APPEND PROPERTY LINK_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/deploy_qt_windows.ps1")
endfunction()

if(BUILD_QT_GUI)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets)
    # Qt 6.8.3 still adds the unused legacy AGL framework through this wrapper.
    # New macOS SDKs no longer provide it; newer Qt versions omit it upstream.
    if(APPLE AND TARGET WrapOpenGL::WrapOpenGL)
        get_target_property(az_qt_gl_links WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
        if(az_qt_gl_links)
            set(az_qt_gl_original "${az_qt_gl_links}")
            list(FILTER az_qt_gl_links EXCLUDE REGEX "(^-framework AGL$|^AGL$|(^|/)AGL[.]framework(/.*)?$)")
            if(NOT "${az_qt_gl_links}" STREQUAL "${az_qt_gl_original}")
                set_property(TARGET WrapOpenGL::WrapOpenGL PROPERTY INTERFACE_LINK_LIBRARIES "${az_qt_gl_links}")
                message(STATUS "macOS: omitted obsolete AGL framework from the Qt OpenGL wrapper")
            endif()
        endif()
    endif()
    get_target_property(az_qt_type Qt6::Core TYPE)
    if(az_qt_type STREQUAL "STATIC_LIBRARY")
        message(FATAL_ERROR "Use a shared Qt SDK. The desktop packaging recipes require dynamic Qt libraries.")
    endif()
    if(WIN32 AND NOT MSVC)
        message(FATAL_ERROR "Use the MSVC x64 Qt SDK with the MSVC compiler on Windows.")
    endif()
    add_library(az_qt_frontend STATIC src/qt/qt_window.cpp src/qt/qt_window.hpp
        src/qt/language.cpp src/qt/language.hpp src/qt/translations.qrc)
    set_target_properties(az_qt_frontend PROPERTIES AUTOMOC ON AUTORCC ON)
    target_link_libraries(az_qt_frontend PUBLIC Qt6::Widgets)
    az_qt_target(az_qt_frontend)
    qt_add_executable(astrozip_gui WIN32 MACOSX_BUNDLE src/qt/qt_main.cpp src/qt/resources.qrc)
    set_target_properties(astrozip_gui PROPERTIES AUTORCC ON)
    target_link_libraries(astrozip_gui PRIVATE az_qt_frontend)
    az_qt_target(astrozip_gui)
    add_dependencies(astrozip_gui astrozip)
    if(APPLE)
        set_target_properties(astrozip_gui PROPERTIES
            OUTPUT_NAME AstroZip
            MACOSX_BUNDLE_BUNDLE_NAME AstroZip
            MACOSX_BUNDLE_GUI_IDENTIFIER org.astrozip.desktop
            MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
            MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
            MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Info.plist.in)
        add_custom_command(TARGET astrozip_gui POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:astrozip> $<TARGET_FILE_DIR:astrozip_gui>/astrozip-cli
            VERBATIM)
        add_custom_target(az_qt_helper ALL
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:astrozip> $<TARGET_FILE_DIR:astrozip_gui>/astrozip-cli
            DEPENDS astrozip astrozip_gui VERBATIM)
        install(TARGETS astrozip_gui BUNDLE DESTINATION .)
    else()
        install(TARGETS astrozip_gui RUNTIME DESTINATION bin)
    endif()
    if(WIN32)
        target_link_libraries(az_qt_frontend PRIVATE shell32)
        find_program(AZ_POWERSHELL NAMES powershell.exe
            HINTS "$ENV{SystemRoot}/System32/WindowsPowerShell/v1.0" REQUIRED NO_DEFAULT_PATH)
        az_deploy_windows_qt(astrozip_gui)
        install(CODE "
            execute_process(COMMAND \"${AZ_POWERSHELL}\" -NoProfile -ExecutionPolicy Bypass
                -File \"${CMAKE_CURRENT_SOURCE_DIR}/tools/deploy_qt_windows.ps1\"
                -qt_bin \"$<TARGET_FILE_DIR:Qt6::qmake>\"
                -binary \"\${CMAKE_INSTALL_PREFIX}/bin/astrozip_gui.exe\"
                -configuration \"\${CMAKE_INSTALL_CONFIG_NAME}\" -compiler \"${CMAKE_CXX_COMPILER}\"
                RESULT_VARIABLE az_deploy_result)
            if(NOT az_deploy_result EQUAL 0)
                message(FATAL_ERROR \"Qt Windows runtime deployment failed\")
            endif()")
    endif()
    install(FILES README-Desktop.md DESTINATION .)
endif()

if(WIN32)
    enable_language(RC)
    target_sources(astrozip PRIVATE src/gui/app_icon.rc)
    target_include_directories(astrozip PRIVATE src/gui)
    if(BUILD_WINDOWS_GUI)
        if(NOT BUILD_QT_GUI)
            add_executable(astrozip_gui WIN32 src/gui/gui_main.cpp src/gui/gui_application.cpp)
            target_link_libraries(astrozip_gui PRIVATE ole32 shell32 comctl32 uuid advapi32 comdlg32 gdi32 user32)
            if(MSVC)
                target_compile_options(astrozip_gui PRIVATE /utf-8 /W4 /permissive-)
            else()
                target_compile_options(astrozip_gui PRIVATE -Wall -Wextra)
                target_link_options(astrozip_gui PRIVATE -municode)
            endif()
            install(TARGETS astrozip_gui RUNTIME DESTINATION bin)
        endif()
        target_sources(astrozip_gui PRIVATE src/gui/gui_manifest.rc)
        target_include_directories(astrozip_gui PRIVATE src/gui)
        target_compile_definitions(astrozip_gui PRIVATE UNICODE _UNICODE NOMINMAX _WIN32_WINNT=0x0A00)
        if(MSVC)
            target_link_options(astrozip_gui PRIVATE /MANIFEST:NO)
        endif()
        add_library(astrozip_shell SHARED src/shell/shell_main.cpp src/shell/astrozip_shell.def)
        target_include_directories(astrozip_shell PRIVATE src/gui)
        target_compile_definitions(astrozip_shell PRIVATE UNICODE _UNICODE NOMINMAX _WIN32_WINNT=0x0A00)
        target_link_libraries(astrozip_shell PRIVATE ole32 shell32 uuid user32)
        set_target_properties(astrozip_shell PROPERTIES PREFIX "")
        if(MSVC)
            target_compile_options(astrozip_shell PRIVATE /utf-8 /W4 /permissive-)
        else()
            target_compile_options(astrozip_shell PRIVATE -Wall -Wextra)
        endif()
        set_property(TARGET astrozip_gui APPEND PROPERTY LINK_DEPENDS
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/install_shell.ps1
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/trust_shell_certificate.ps1
            ${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/AppxManifest.xml
            ${CMAKE_CURRENT_SOURCE_DIR}/src/gui/astrozip.ico
            ${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/Assets/StoreLogo.png
            ${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/Assets/Square44x44Logo.png
            ${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/Assets/Square150x150Logo.png)
        add_custom_command(TARGET astrozip_gui POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/tools/install_shell.ps1 $<TARGET_FILE_DIR:astrozip_gui>/install_shell.ps1
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/tools/trust_shell_certificate.ps1 $<TARGET_FILE_DIR:astrozip_gui>/trust_shell_certificate.ps1
            COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows $<TARGET_FILE_DIR:astrozip_gui>/shell_package
            VERBATIM)
        add_dependencies(astrozip_gui astrozip astrozip_shell)
        install(TARGETS astrozip_shell RUNTIME DESTINATION bin LIBRARY DESTINATION bin)
        install(FILES tools/install_shell.ps1 tools/trust_shell_certificate.ps1 DESTINATION bin)
        install(DIRECTORY packaging/windows/ DESTINATION bin/shell_package)
    endif()
endif()
install(FILES LICENSE THIRD_PARTY_NOTICES.md DESTINATION .)
install(DIRECTORY licenses/ DESTINATION licenses)
include(CTest)
if(BUILD_TESTING)
    if(BUILD_QT_GUI)
        find_package(Qt6 REQUIRED COMPONENTS Test)
        add_executable(az_qt_smoke tests/qt_smoke.cpp)
        set_target_properties(az_qt_smoke PROPERTIES AUTOMOC ON)
        target_link_libraries(az_qt_smoke PRIVATE az_qt_frontend Qt6::Test)
        az_qt_target(az_qt_smoke)
        if(WIN32)
            az_deploy_windows_qt(az_qt_smoke)
        endif()
        add_dependencies(az_qt_smoke astrozip astrozip_gui)
        add_test(NAME qt_smoke COMMAND az_qt_smoke)
        set_tests_properties(qt_smoke PROPERTIES TIMEOUT 180 ENVIRONMENT
            "QT_QPA_PLATFORM=offscreen;ASTROZIP_TEST_CLI=$<TARGET_FILE:astrozip>;ASTROZIP_TEST_GUI=$<TARGET_FILE:astrozip_gui>")
    endif()
    az_target(az_vectors tests/vectors.cpp)
    add_test(NAME vectors COMMAND az_vectors)
    add_executable(az_gui_vectors tests/gui_vectors.cpp)
    target_include_directories(az_gui_vectors PRIVATE src/gui)
    if(MSVC)
        target_compile_options(az_gui_vectors PRIVATE /utf-8 /W4 /permissive-)
    else()
        target_compile_options(az_gui_vectors PRIVATE -Wall -Wextra)
    endif()
    if(WIN32)
        target_compile_definitions(az_gui_vectors PRIVATE UNICODE _UNICODE NOMINMAX)
        target_link_libraries(az_gui_vectors PRIVATE shell32)
    endif()
    add_test(NAME gui_vectors COMMAND az_gui_vectors)
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        if(BUILD_QT_GUI)
            add_test(NAME i18n_catalogs COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/i18n_catalogs.py)
        endif()
        add_test(NAME integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test.py $<TARGET_FILE:astrozip>)
        if(NOT WIN32)
            add_test(NAME cancellation COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/cancellation.py $<TARGET_FILE:astrozip>)
        endif()
        add_test(NAME hardware_feed COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/hardware_feed.py $<TARGET_FILE:astrozip>)
        if(WIN32 AND BUILD_WINDOWS_GUI)
            add_executable(az_shell_vectors tests/shell_vectors.cpp)
            target_compile_definitions(az_shell_vectors PRIVATE UNICODE _UNICODE NOMINMAX)
            target_link_libraries(az_shell_vectors PRIVATE ole32 shell32 uuid)
            if(MSVC)
                target_compile_options(az_shell_vectors PRIVATE /utf-8 /W4 /permissive-)
            else()
                target_link_options(az_shell_vectors PRIVATE -municode)
            endif()
            add_dependencies(az_shell_vectors astrozip_shell)
            add_test(NAME shell_vectors COMMAND az_shell_vectors $<TARGET_FILE:astrozip_shell>)
            if(NOT BUILD_QT_GUI)
                add_test(NAME gui_smoke COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/gui_smoke.py $<TARGET_FILE:astrozip_gui>)
                set_tests_properties(gui_smoke PROPERTIES TIMEOUT 180)
            endif()
        endif()
        if(WIN32)
            add_test(NAME gui_cancellation COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/gui_cancellation.py $<TARGET_FILE:astrozip>)
        endif()
        add_test(NAME cleanup COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/cleanup.py $<TARGET_FILE:astrozip>)
        add_test(NAME defaults COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/defaults.py $<TARGET_FILE:astrozip>)
        add_test(NAME parallel_io COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/parallel_io.py $<TARGET_FILE:astrozip>)
        add_test(NAME native_reader COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/native_reader.py $<TARGET_FILE:astrozip>)
        add_test(NAME io_probe COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/io_probe.py $<TARGET_FILE:astrozip> $<TARGET_FILE:az_io_probe>)
        add_test(NAME concurrency COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/concurrency.py $<TARGET_FILE:astrozip>)
        add_test(NAME predictive COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/predictive.py $<TARGET_FILE:astrozip>)
        find_program(POWERSHELL_EXECUTABLE NAMES pwsh)
        if(POWERSHELL_EXECUTABLE)
            add_test(NAME directory_compare COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_compare_directories.py ${POWERSHELL_EXECUTABLE})
        endif()
        add_test(NAME integrity_edges COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/edge.py $<TARGET_FILE:astrozip>)
    endif()
endif()

endif() # ASTROZIP_BUILD_APPS

if(ASTROZIP_BUILD_SDK AND ASTROZIP_SDK_SHARED AND ASTROZIP_SDK_EXAMPLES AND ASTROZIP_BUILD_APPS AND BUILD_TESTING AND Python3_Interpreter_FOUND)
    add_test(NAME sdk_api COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/sdk_api.py
        $<TARGET_FILE:astrozip_codec> $<TARGET_FILE:astrozip> $<TARGET_FILE:astrozip_sdk_example>)
    set_tests_properties(sdk_api PROPERTIES TIMEOUT 120)
    add_test(NAME sdk_consumer COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/sdk_consumer.py
        ${CMAKE_COMMAND} ${CMAKE_BINARY_DIR} "$<CONFIG>" ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(sdk_consumer PROPERTIES TIMEOUT 180)
endif()
