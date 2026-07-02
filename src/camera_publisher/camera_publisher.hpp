/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file camera_publisher.hpp
 *
 * @brief Generic ROS2 publisher for camera images.
 *
 * Responsibilities:
 *   - Publish camera images to ROS2 topics
 *   - Publish camera info
 */

#pragma once

#include <image_transport/image_transport.hpp>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/camera_info.hpp>
#include <sensor_msgs/msg/image.hpp>

namespace vision {

class CameraPublisher {
public:
  /*
   * Constructor
   *
   * Parameters:
   *   node        - pointer to ROS2 node
   *   topic       - topic name where images will be published
   *   frame_id    - camera frame ID
   */
  CameraPublisher(rclcpp::Node *node, const std::string &topic,
                  const std::string &frame_id);

  /*
   * Publish camera frame
   *
   * Parameters:
   *   img - ROS Image message
   */
  void publish(sensor_msgs::msg::Image::UniquePtr img);

private:
  /*
   * Create default camera info message
   */
  sensor_msgs::msg::CameraInfo::UniquePtr createCameraInfo(uint32_t width,
                                                           uint32_t height);

private:
  rclcpp::Node *node_;

  /// Camera frame ID
  std::string frame_id_;

  /// Publisher for camera images
  image_transport::CameraPublisher camera_pub_;
};

} // namespace vision