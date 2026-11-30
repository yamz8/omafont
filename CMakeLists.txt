cmake_minimum_required(VERSION 3.21)
project(omafont LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB omafont_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM omafont_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(omafont_core STATIC ${omafont_sources})
target_include_directories(omafont_core PUBLIC src)
target_link_libraries(omafont_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
target_compile_options(omafont_core PUBLIC -Wall -Wextra)

add_executable(omafont src/main.cpp src/resources.qrc)
target_link_libraries(omafont PRIVATE omafont_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(omafont_tests tests/omafont_tests.cpp src/resources.qrc)
target_link_libraries(omafont_tests PRIVATE omafont_core Qt6::Test)
add_test(NAME omafont_tests COMMAND omafont_tests)
set_tests_properties(omafont_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS omafont RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/omafont.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/omafont.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES share/omafont.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/omafont)
