cmake_minimum_required(VERSION 3.21)
project(noxide LANGUAGES CXX)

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
file(GLOB noxide_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM noxide_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(noxide_core STATIC ${noxide_sources})
target_include_directories(noxide_core PUBLIC src)
target_link_libraries(noxide_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
target_compile_options(noxide_core PUBLIC -Wall -Wextra)

add_executable(noxide src/main.cpp src/resources.qrc)
target_link_libraries(noxide PRIVATE noxide_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(noxide_tests tests/noxide_tests.cpp src/resources.qrc)
target_link_libraries(noxide_tests PRIVATE noxide_core Qt6::Test)
add_test(NAME noxide_tests COMMAND noxide_tests)
set_tests_properties(noxide_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS noxide RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/noxide.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/noxide.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES share/noxide.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/noxide)
