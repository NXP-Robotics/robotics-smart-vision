/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file camera_publisher.cpp
 *
 * @brief Implementation of a generic ROS2 camera publisher.
 *
 * Responsibilities:
 *   - Convert Camera data into ROS messages
 *   - Publish ROS messages
 *
 * TODO:
 *   - Move the camera publisher to te same publisher of the models
 */

#include "camera_publisher.hpp"

namespace vision {

// ======================================================
// CONSTRUCTOR
// ======================================================

CameraPublisher::CameraPublisher(rclcpp::Node *node, const std::string &topic,
                                 const std::string &frame_id)
    : node_(node), frame_id_(frame_id) {
  /*
   * Create image transport publisher
   */
  auto publisher_options = rclcpp::PublisherOptions{};
  publisher_options.qos_overriding_options =
      rclcpp::QosOverridingOptions::with_default_policies();

  camera_pub_ = image_transport::create_camera_publisher(
      node_, topic, rmw_qos_profile_default, publisher_options);

  RCLCPP_INFO(node_->get_logger(), "Camera publisher created on topic: %s",
              topic.c_str());
}

// ======================================================
// PUBLISH FRAME
// ======================================================

void CameraPublisher::publish(sensor_msgs::msg::Image::UniquePtr img) {
  if (!img) {
    RCLCPP_WARN(node_->get_logger(), "Received null image");
    return;
  }

  /*
   * Create camera info
   */
  auto ci = createCameraInfo(img->width, img->height);

  /*
   * Set timestamps
   */
  auto stamp = node_->get_clock()->now();
  img->header.stamp = stamp;
  img->header.frame_id = frame_id_;
  ci->header.stamp = stamp;
  ci->header.frame_id = frame_id_;

  /*
   * Publish
   */
  camera_pub_.publish(std::move(img), std::move(ci));

  RCLCPP_DEBUG(node_->get_logger(), "Published camera frame");
}

// ======================================================
// CREATE CAMERA INFO
// ======================================================

sensor_msgs::msg::CameraInfo::UniquePtr
CameraPublisher::createCameraInfo(uint32_t width, uint32_t height) {
  auto ci = std::make_unique<sensor_msgs::msg::CameraInfo>();

  /*
   * Basic info
   */
  ci->width = width;
  ci->height = height;
  // TODO may need to add some other info later for more complex tasks
  return ci;
}

} // namespace vision