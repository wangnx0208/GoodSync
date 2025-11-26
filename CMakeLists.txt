# Optional example targets
option(BUILD_EXAMPLES "Build example CLIs" OFF)
cmake_minimum_required(VERSION 3.16)
project(GoodSync LANGUAGES C CXX)
set(CMAKE_BUILD_WITH_INSTALL_RPATH ON)
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH ON)

# Standards
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Auto Qt processing
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Platform defines to match previous Makefile
if(UNIX AND NOT APPLE AND NOT WIN32)
  add_compile_definitions(LINUX)
endif()

# Include paths
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src/core)

# Core sources (C)
set(CORE_SRCS
  src/core/dir.c
  src/core/file.c
  src/core/diff.c
  src/core/log.c
  src/core/pthread_pool.c
  src/core/config.c
  src/core/utils.c
)

# Build core as a static library to share between CLI and GUI if needed
add_library(core STATIC ${CORE_SRCS})
# Core is pure C, disable Qt AUTOMOC/AUTOUIC/AUTORCC for it
set_target_properties(core PROPERTIES
  AUTOMOC OFF
  AUTOUIC OFF
  AUTORCC OFF
)
# pthread for Linux
if(UNIX AND NOT APPLE AND NOT WIN32)
  target_link_libraries(core PUBLIC pthread)
endif()

# Build example CLI only when explicitly enabled
if(BUILD_EXAMPLES)
  add_executable(core_example src/core/main.c)
  target_link_libraries(core_example PRIVATE core)
endif()

# CLI executable
add_executable(fsyncpro src/main.c)
# fsyncpro is pure C, disable Qt AUTOMOC/AUTOUIC/AUTORCC for it
set_target_properties(fsyncpro PROPERTIES
  AUTOMOC OFF
  AUTOUIC OFF
  AUTORCC OFF
)
# Link core
target_link_libraries(fsyncpro PRIVATE core)

# Qt GUI (Qt6 Widgets)
find_package(Qt6 COMPONENTS Widgets REQUIRED)

set(GUI_SRCS
  src/gui/main.cpp
  src/gui/mainwindow.cpp
  src/gui/taskeditordialog.cpp
  src/gui/settingsdialog.cpp
)
set(GUI_UIS
  src/gui/mainwindow.ui
  src/gui/taskeditordialog.ui
  src/gui/settingsdialog.ui
)

add_executable(fsync_gui
  ${GUI_SRCS}
  ${GUI_UIS}
)
# Make sure fsyncpro is built before fsync_gui runs
add_dependencies(fsync_gui fsyncpro)
# Link Qt and (optionally) core if GUI needs it
# If your GUI only uses QProcess to call fsyncpro, core is not required.
# Keep it linked for compatibility with original Makefile.
target_link_libraries(fsync_gui PRIVATE Qt6::Widgets core)

# Installation rules (optional)
include(GNUInstallDirs)
install(TARGETS fsyncpro fsync_gui RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
