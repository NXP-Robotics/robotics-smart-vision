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
 *
 * Notes:
 *   - Currently supports only Object detection
 */

#include "ros_publisher.hpp"
#include "model_metadata.hpp"

namespace vision {

// ======================================================
// CONSTRUCTOR
// ======================================================

ROSPublisher::ROSPublisher(
    rclcpp::Node* node,
    const std::string& topic,
    const std::string& model_type)
    : node_(node)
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
// GENERIC ENTRY POINT
// ======================================================

void ROSPublisher::publish(
    const VisionResult& result,
    const std::string& model_type)
{
    /*
     * Dispatch based on model type.
     * Currently only Detection is supported.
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

} // namespace vision
