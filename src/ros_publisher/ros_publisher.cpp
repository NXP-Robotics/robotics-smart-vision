/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file ros_publisher.cpp
 *
 * @brief Implementation of a generic ROS2 publisher for perception outputs.
 *
 * Responsibilities:
 *   - Dispatch publishing logic based on model type
 *   - Convert VisionResult into ROS messages
 *   - Publish ROS messages
 *   - Publish src camera images and info
 *
 * Supported Nodes:
 *   - camera_node: Camera image acquisition and publishing
 *   - object_detection_node: Real-time object detection
 *   - monocular_depth_node: Monocular depth estimation
 *   - segmentation_node: Semantic segmentation
 */

#include "ros_publisher.hpp"
#include "model_metadata.hpp"

namespace vision {

// ======================================================
// CONSTRUCTOR - Perception Models
// ======================================================

ROSPublisher::ROSPublisher(
    rclcpp::Node* node,
    const std::string& topic,
    const std::string& model_type)
    : node_(node), is_camera_(false)
{
    if (model_type == "detection") {
        /*
         * Create ROS2 publisher for detection messages
         */
        det_pub_ =
            node_->create_publisher<
            vision_msgs::msg::Detection2DArray>(
                topic, PUBLISHER_QUEUE_DEPTH);
    } else if (model_type == "depth_estimation") {
        depth_map_pub_ =
            node_->create_publisher<
            sensor_msgs::msg::Image>(
                "depth/image",
                PUBLISHER_QUEUE_DEPTH);
    } else if (model_type == "segmentation") {
        seg_pub_ =
            node_->create_publisher<
            sensor_msgs::msg::Image>(
                "segmentation/image",
                PUBLISHER_QUEUE_DEPTH);
    } else {
        RCLCPP_WARN(
            node_->get_logger(),
            "ROSPublisher: Unsupported model type: %s",
            model_type.c_str());
    }
}

// ======================================================
// CONSTRUCTOR - Camera
// ======================================================

ROSPublisher::ROSPublisher(
    rclcpp::Node* node,
    const std::string& topic,
    const std::string& frameId,
    bool is_camera)
    : node_(node), frameId_(frameId), is_camera_(is_camera)
{
    if (is_camera_) {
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
}

// ======================================================
// GENERIC ENTRY POINT - Perception Models
// ======================================================

void ROSPublisher::publish(
    const VisionResult& result,
    const std::string& model_type)
{
    /*
     * Dispatch based on model type.
     */
    if (model_type == "detection") {

        publishDetections(result);

    } else if (model_type == "depth_estimation") {

        publishDepthMap(result);

    } else if (model_type == "segmentation") {

        publishSegmentation(result);

    } else {
        RCLCPP_WARN(
            node_->get_logger(),
            "ROSPublisher: Unsupported model type: %s",
            model_type.c_str());
    }
}

// ======================================================
// PUBLISH CAMERA FRAME
// ======================================================

void ROSPublisher::publishCamera(sensor_msgs::msg::Image::UniquePtr img) {
    if (!is_camera_) {
        RCLCPP_WARN(node_->get_logger(), 
                    "publishCamera called on non-camera publisher");
        return;
    }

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
    img->header.frame_id = frameId_;
    ci->header.stamp = stamp;
    ci->header.frame_id = frameId_;

    /*
     * Publish
     */
    camera_pub_.publish(std::move(img), std::move(ci));

    RCLCPP_DEBUG(node_->get_logger(), "Published camera frame");
}

// ======================================================
// DETECTIONS PUBLISHING
// ======================================================

void ROSPublisher::publishDetections(
    const VisionResult& result)
{
    /*
     * Create ROS message
     */
    vision_msgs::msg::Detection2DArray msg;

    /*
     * Set message header
     */
    msg.header.stamp = node_->get_clock()->now();
    msg.header.frame_id = "camera";

    /*
     * Convert all detections from VisionResult
     */
    for (const auto& d : result.detections) {

        vision_msgs::msg::Detection2D det;

        //--------------------------------------------------
        // Convert bounding box (top-left format → center format)
        //--------------------------------------------------

        det.bbox.center.position.x = d.x + d.w * 0.5f;
        det.bbox.center.position.y = d.y + d.h * 0.5f;

        det.bbox.size_x = d.w;
        det.bbox.size_y = d.h;

        //--------------------------------------------------
        // Convert classification hypothesis
        //--------------------------------------------------

        vision_msgs::msg::ObjectHypothesisWithPose hyp;

        if (d.classId >= 0 &&
            d.classId < static_cast<int>(CocoLabels.size())) {
            hyp.hypothesis.class_id = CocoLabels[d.classId];
        }
        else {
            hyp.hypothesis.class_id = "unknown";
        }

        hyp.hypothesis.score = d.score;

        det.results.push_back(hyp);

        //--------------------------------------------------
        // Add detection to message
        //--------------------------------------------------

        msg.detections.push_back(det);
    }

    /*
     * Publish message
     */
    det_pub_->publish(msg);
}

//--------------------------------------------------
// Monocular Depth Estimation
//--------------------------------------------------
void ROSPublisher::publishDepthMap(
        const VisionResult& result)
{
    sensor_msgs::msg::Image msg;

    msg.header.stamp = node_->get_clock()->now();
    msg.header.frame_id = "camera";

    msg.width  = result.depth.width;
    msg.height = result.depth.height;

    msg.encoding = "32FC1";
    msg.step = result.depth.width * sizeof(float);

    msg.data.resize(
            result.depth.data.size() * sizeof(float));

    std::memcpy(
            msg.data.data(),
            result.depth.data.data(),
            msg.data.size());

    depth_map_pub_->publish(msg);
}

//--------------------------------------------------
// Semantic Segmentation
//--------------------------------------------------
void ROSPublisher::publishSegmentation(const VisionResult& result)
{
    const int width  = result.segmentation.width;
    const int height = result.segmentation.height;

    sensor_msgs::msg::Image msg;

    msg.header.stamp = node_->get_clock()->now();
    msg.header.frame_id = "camera";

    msg.height = height;
    msg.width  = width;

    msg.encoding = "rgb8";
    msg.is_bigendian = 0;
    msg.step = width * 3;

    msg.data = result.segmentation.rgb;

    seg_pub_->publish(msg);
}

// ======================================================
// CREATE CAMERA INFO
// ======================================================

sensor_msgs::msg::CameraInfo::UniquePtr
ROSPublisher::createCameraInfo(uint32_t width, uint32_t height) {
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
