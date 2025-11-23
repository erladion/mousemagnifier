cmake_minimum_required(VERSION 3.5)

project(mousemagnifier VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)

if (LINUX)
    find_package(X11 REQUIRED)
endif()

if (WIN32)
  find_package(PkgConfig REQUIRED)

  # This asks PkgConfig to find the libraries and create "PkgConfig::" targets
  pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavdevice
    libavformat
    libavcodec
    libavutil
    libswscale
  )
endif()

if(WIN32)
  set(PROJECT_SOURCES
    main.cpp
    mainwindow.cpp
    mainwindow.h
    ffmpegcaptureworker.cpp
    ffmpegcaptureworker.h
  )
elseif(LINUX)
  set(PROJECT_SOURCES
    main.cpp
    mainwindow.cpp
    mainwindow.h
    x11captureworker.h
    x11captureworker.cpp
  )
endif()

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)

qt_add_executable(mousemagnifier
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
        captureworkerinterface.h
        xshmbuffer.h xshmbuffer.cpp
    )
# Define target properties for Android with Qt 6 as:
#    set_property(TARGET mousemagnifier APPEND PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
#                 ${CMAKE_CURRENT_SOURCE_DIR}/android)
# For more information, see https://doc.qt.io/qt-6/qt-add-executable.html#target-creation
else()
    if(ANDROID)
        add_library(mousemagnifier SHARED
            ${PROJECT_SOURCES}
        )
# Define properties for Android with Qt 5 after find_package() calls as:
#    set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    else()
        add_executable(mousemagnifier
            ${PROJECT_SOURCES}
        )
    endif()
endif()

if(WIN32)
  target_link_libraries(
    mousemagnifier
    PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    PkgConfig::FFMPEG
  )
elseif(LINUX)
  target_link_libraries(
    mousemagnifier
    PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    X11
    Xcomposite
    Xext
  )
endif()

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.mousemagnifier)
endif()
set_target_properties(mousemagnifier PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS mousemagnifier
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(mousemagnifier)
endif()
