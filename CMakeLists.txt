cmake_minimum_required(VERSION 3.8)
project(imx_smart_vision)

# Compiler warnings
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(PkgConfig REQUIRED)

pkg_check_modules(GLIB REQUIRED glib-2.0)
pkg_check_modules(GOBJECT REQUIRED gobject-2.0)

# TensorFlow Lite (Yocto: no pkg-config, no CMake target)
find_library(
  TFLITE_LIB
  NAMES tensorflow-lite
  PATHS ${CMAKE_SYSROOT}/usr/lib
  REQUIRED
)

message(STATUS "TensorFlow Lite library: ${TFLITE_LIB}")

# =========================
# Find libcamera
# =========================
pkg_check_modules(LIBCAMERA REQUIRED libcamera)
include_directories(${LIBCAMERA_INCLUDE_DIRS})
link_directories(${LIBCAMERA_LIBRARY_DIRS})
message(STATUS "libcamera found: ${LIBCAMERA_LIBRARIES}")

# =========================
# Find ROS 2 dependencies
# =========================
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(vision_msgs REQUIRED)
find_package(image_transport REQUIRED)

# =========================
# Find GStreamer
# =========================
pkg_check_modules(GSTREAMER REQUIRED gstreamer-1.0)
pkg_check_modules(GSTREAMER_APP REQUIRED gstreamer-app-1.0)
pkg_check_modules(GSTREAMER_PBUTILS REQUIRED gstreamer-pbutils-1.0)

include_directories(
  ${GSTREAMER_INCLUDE_DIRS}
  ${GSTREAMER_APP_INCLUDE_DIRS}
  ${GSTREAMER_PBUTILS_INCLUDE_DIRS}
)

link_directories(
  ${GSTREAMER_LIBRARY_DIRS}
  ${GSTREAMER_APP_LIBRARY_DIRS}
  ${GSTREAMER_PBUTILS_LIBRARY_DIRS}
)

# Add Cairo library
pkg_check_modules(CAIRO REQUIRED cairo)

include_directories(${CAIRO_INCLUDE_DIRS})
link_directories(${CAIRO_LIBRARY_DIRS})

# pkg_check_modules(TFLITE REQUIRED tensorflow-lite)

# =========================
# Find NNstreamer
# =========================
pkg_check_modules(NNSTREAMER REQUIRED nnstreamer)
include_directories(${NNSTREAMER_INCLUDE_DIRS})
link_directories(${NNSTREAMER_LIBRARY_DIRS})

# =========================
# Find NNstreamer-edge
# =========================
find_library(
  NNSTREAMER_EDGE_LIB
  NAMES nnstreamer-edge
  PATHS ${CMAKE_SYSROOT}/usr/lib
  REQUIRED
)

message(STATUS "NNStreamer Edge lib: ${NNSTREAMER_EDGE_LIB}")

install(
  DIRECTORY config/
  DESTINATION share/${PROJECT_NAME}/config
)

install(
  DIRECTORY launch/
  DESTINATION share/${PROJECT_NAME}/launch
)

# =========================
# Find NNstreamer examples
# =========================
if(NOT DEFINED NNSTREAMER_EXAMPLES_SRC)
  message(FATAL_ERROR "NNSTREAMER_EXAMPLES_SRC not defined")
endif()

include_directories(
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${CMAKE_CURRENT_SOURCE_DIR}/src/ros_publisher
  ${CMAKE_CURRENT_SOURCE_DIR}/src/nn_decoder
  ${CMAKE_CURRENT_SOURCE_DIR}/src/nnstreamer
  ${CMAKE_CURRENT_SOURCE_DIR}/src/perception_nodes/object_detection_node
)

file(
  GLOB
  VISION_PKG_COMMON
  ${CMAKE_CURRENT_SOURCE_DIR}/src/nnstreamer/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/ros_publisher/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/nn_decoder/*.cpp
)

file(
  GLOB
  NNSTREAMER_EXAMPLES_SOURCES
  CONFIGURE_DEPENDS
  ${NNSTREAMER_EXAMPLES_SRC}/common/cpp/src/*.cpp
)

if(NOT NNSTREAMER_EXAMPLES_SOURCES)
  message(
    FATAL_ERROR
    "No nnstreamer examples sources found in "
    "${NNSTREAMER_EXAMPLES_SRC}/common/cpp/src"
  )
endif()

add_library(
  nnstreamerexamples
  ${NNSTREAMER_EXAMPLES_SOURCES}
)

target_link_libraries(
  nnstreamerexamples
  ${GLIB_LIBRARIES}
  ${GOBJECT_LIBRARIES}
  ${GSTREAMER_LIBRARIES}
  ${GSTREAMER_APP_LIBRARIES}
  ${GSTREAMER_PBUTILS_LIBRARIES}
  ${TFLITE_LIB}
  ${CAIRO_LIBRARIES}
)

target_include_directories(
  nnstreamerexamples
  PUBLIC
  ${NNSTREAMER_EXAMPLES_SRC}/common/cpp/include
  ${GLIB_INCLUDE_DIRS}
  ${GOBJECT_INCLUDE_DIRS}
  ${GSTREAMER_INCLUDE_DIRS}
  ${GSTREAMER_APP_INCLUDE_DIRS}
  ${GSTREAMER_PBUTILS_INCLUDE_DIRS}
  ${CMAKE_SYSROOT}/usr/include
  ${CAIRO_INCLUDE_DIRS}
  ${NNSTREAMER_INCLUDE_DIRS}
)

# Check OpenMP library
find_package(OpenMP REQUIRED)

# =========================
# Build the nodes
# =========================

## Camera node
add_executable(
  camera_node
  ${CMAKE_CURRENT_SOURCE_DIR}/src/perception_nodes/camera_node/camera_node.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/ros_publisher/ros_publisher.cpp
)

ament_target_dependencies(
  camera_node
  rclcpp
  sensor_msgs
  image_transport
  vision_msgs
)

target_include_directories(
  camera_node
  PRIVATE
  ${LIBCAMERA_INCLUDE_DIRS}
  ${CMAKE_CURRENT_SOURCE_DIR}/src/ros_publisher
)

target_link_libraries(
  camera_node
  ${LIBCAMERA_LIBRARIES}
)

## Object Detection node
add_executable(
  object_detection_node
  ${CMAKE_CURRENT_SOURCE_DIR}/src/perception_nodes/object_detection_node/object_detection_node.cpp
  ${VISION_PKG_COMMON}
)

ament_target_dependencies(
  object_detection_node
  rclcpp
  vision_msgs
  sensor_msgs
  image_transport
)

target_include_directories(
  object_detection_node
  PRIVATE
  ${GSTREAMER_INCLUDE_DIRS}
  ${GSTREAMER_APP_INCLUDE_DIRS}
  ${GSTREAMER_PBUTILS_INCLUDE_DIRS}
)

target_link_libraries(
  object_detection_node
  ${GSTREAMER_LIBRARIES}
  ${GSTREAMER_APP_LIBRARIES}
  ${GSTREAMER_PBUTILS_LIBRARIES}
  ${NNSTREAMER_LIBRARIES}
  ${CAIRO_LIBRARIES}
  ${GLIB_LIBRARIES}
  ${GOBJECT_LIBRARIES}
  ${TFLITE_LIB}
  ${NNSTREAMER_EDGE_LIB}
  ${CMAKE_SYSROOT}/usr/include
  nnstreamerexamples
)

## Monocular Depth node
add_executable(monocular_depth_node
 ${CMAKE_CURRENT_SOURCE_DIR}/src/perception_nodes/monocular_depth_node/monocular_depth_node.cpp
 ${VISION_PKG_COMMON}
)

ament_target_dependencies(monocular_depth_node
  rclcpp
  sensor_msgs
  vision_msgs
  image_transport
)

target_include_directories(monocular_depth_node PRIVATE
  ${GSTREAMER_INCLUDE_DIRS}
  ${GSTREAMER_APP_INCLUDE_DIRS}
  ${GSTREAMER_PBUTILS_INCLUDE_DIRS}
)
target_link_libraries(monocular_depth_node
  ${GSTREAMER_LIBRARIES}
  ${GSTREAMER_APP_LIBRARIES}
  ${GSTREAMER_PBUTILS_LIBRARIES}
  ${NNSTREAMER_LIBRARIES}
  ${CAIRO_LIBRARIES}
  ${GLIB_LIBRARIES}
  ${GOBJECT_LIBRARIES}
  ${TFLITE_LIB}
  ${NNSTREAMER_EDGE_LIB}
  ${CMAKE_SYSROOT}/usr/include
  nnstreamerexamples
)

## Semantic segmentation node
add_executable(segmentation_node
 ${CMAKE_CURRENT_SOURCE_DIR}/src/perception_nodes/segmentation_node/segmentation_node.cpp
 ${VISION_PKG_COMMON}
)

ament_target_dependencies(segmentation_node
  rclcpp
  sensor_msgs
  vision_msgs
  image_transport
)

target_include_directories(segmentation_node PRIVATE
  ${GSTREAMER_INCLUDE_DIRS}
  ${GSTREAMER_APP_INCLUDE_DIRS}
  ${GSTREAMER_PBUTILS_INCLUDE_DIRS}
)

target_link_libraries(segmentation_node
  ${GSTREAMER_LIBRARIES}
  ${GSTREAMER_APP_LIBRARIES}
  ${GSTREAMER_PBUTILS_LIBRARIES}
  ${NNSTREAMER_LIBRARIES}
  ${CAIRO_LIBRARIES}
  ${GLIB_LIBRARIES}
  ${GOBJECT_LIBRARIES}
  ${TFLITE_LIB}
  ${NNSTREAMER_EDGE_LIB}
  ${CMAKE_SYSROOT}/usr/include
  nnstreamerexamples
)

# =========================
# Install
# =========================
install(
  TARGETS 
    camera_node
    object_detection_node
    monocular_depth_node
    segmentation_node
  DESTINATION lib/${PROJECT_NAME}
)

# =========================
# Testing
# =========================
if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)

  # the following line skips the linter which checks for copyrights
  # comment the line when a copyright and license is added to all source files
  set(ament_cmake_copyright_FOUND TRUE)

  # the following line skips cpplint (only works in a git repo)
  # comment the line when this package is in a git repo and when
  # a copyright and license is added to all source files
  set(ament_cmake_cpplint_FOUND TRUE)

  ament_lint_auto_find_test_dependencies()
endif()

ament_package()