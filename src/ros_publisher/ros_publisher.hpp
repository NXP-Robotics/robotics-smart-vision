/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file ros_publisher.hpp
 *
 * @brief Generic ROS2 publisher for perception outputs.
 *
 * Responsibilities:
 *   - Convert VisionResult into appropriate ROS message types
 *   - Publish messages to ROS2 topics
 * Usage:
 *   ROSPublisher pub(node, "/detections", "detection");
 *   pub.publish(result, "detection");
 */

#pragma once

#include <rclcpp/rclcpp.hpp>
#include <vision_msgs/msg/detection2_d_array.hpp>
#include <sensor_msgs/msg/image.hpp>

#include "nn_decoder/vision_result.hpp"

#define PUBLISHER_QUEUE_DEPTH 10

namespace vision {

class ROSPublisher {
public:

    /*
     * Constructor
     *
     * Parameters:
     *   node  - pointer to ROS2 node
     *   topic - topic name where messages will be published
     *   model_type  - type of model ("detection", "pose", etc.)
     */
    ROSPublisher(
        rclcpp::Node* node,
        const std::string& topic,
        const std::string& model_type);

    /*
     * Generic publish entry point.
     *
     * Dispatches internally to the correct publishing function
     * depending on the model type.
     *
     * Parameters:
     *   result      - decoded inference result
     *   model_type  - type of model ("detection", "pose", etc.)
     */
    void publish(
        const VisionResult& result,
        const std::string& model_type);

private:
    /*
     * Publish depth image
     */
    void publishDepthMap(const VisionResult& result);

    /*
     * Publish detections
     */
    void publishDetections(const VisionResult& result);

    /*
     * Publish semantic segmentation
     */
    void publishSegmentation(const VisionResult& result);

    rclcpp::Node* node_;

    // Publisher for detection messages
    rclcpp::Publisher<
    vision_msgs::msg::Detection2DArray>::SharedPtr det_pub_;

    // Publisher for depth image
    rclcpp::Publisher<
    sensor_msgs::msg::Image>::SharedPtr depth_map_pub_;

    // Publisher for Semantic segmentation
    rclcpp::Publisher<
    sensor_msgs::msg::Image>::SharedPtr seg_pub_;

};

} // namespace vision
