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
 *   - Publish camera images and camera info
 * Usage:
 *   ROSPublisher pub(node, "/detections", "detection");
 *   pub.publish(result, "detection");
 */

#pragma once

#include <rclcpp/rclcpp.hpp>
#include <vision_msgs/msg/detection2_d_array.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <sensor_msgs/msg/camera_info.hpp>
#include <image_transport/image_transport.hpp>

#include "nn_decoder/vision_result.hpp"

#define PUBLISHER_QUEUE_DEPTH 10

namespace vision {

class ROSPublisher {
public:

    /*
     * Constructor for perception model outputs
     *
     * Parameters:
     *   node  - pointer to ROS2 node
     *   topic - topic name where messages will be published
     *   model_type  - type of model ("detection", "depth_estimation", "segmentation")
     */
    ROSPublisher(
        rclcpp::Node* node,
        const std::string& topic,
        const std::string& model_type);

    /*
     * Constructor for camera publishing
     *
     * Parameters:
     *   node      - pointer to ROS2 node
     *   topic     - topic name where images will be published
     *   frameId  - camera frame ID
     */
    ROSPublisher(
        rclcpp::Node* node,
        const std::string& topic,
        const std::string& frameId,
        bool is_camera);

    /*
     * Generic publish entry point for perception models.
     *
     * Dispatches internally to the correct publishing function
     * depending on the model type.
     *
     * Parameters:
     *   result      - decoded inference result
     *   model_type  - type of model ("detection", "depth_estimation", "segmentation")
     */
    void publish(
        const VisionResult& result,
        const std::string& model_type);

    /*
     * Publish camera frame
     *
     * Parameters:
     *   img - ROS Image message
     */
    void publishCamera(sensor_msgs::msg::Image::UniquePtr img);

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

    /*
     * Create default camera info message
     */
    sensor_msgs::msg::CameraInfo::UniquePtr createCameraInfo(
        uint32_t width,
        uint32_t height);

    rclcpp::Node* node_;

    // Camera frame ID (for camera publishing)
    std::string frameId_;

    // Publisher for detection messages
    rclcpp::Publisher<
    vision_msgs::msg::Detection2DArray>::SharedPtr det_pub_;

    // Publisher for depth image
    rclcpp::Publisher<
    sensor_msgs::msg::Image>::SharedPtr depth_map_pub_;

    // Publisher for Semantic segmentation
    rclcpp::Publisher<
    sensor_msgs::msg::Image>::SharedPtr seg_pub_;

    // Publisher for camera images
    image_transport::CameraPublisher camera_pub_;

    // Flag to indicate if this is a camera publisher
    bool is_camera_;
};

} // namespace vision
