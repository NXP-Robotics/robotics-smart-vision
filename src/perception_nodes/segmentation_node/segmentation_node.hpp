/**
 * Copyright 2026
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file segmentation_node.hpp
 * @brief ROS 2 node for semantic segmentation.
 */

#pragma once

#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>

#include "nnstreamer/tensor_frame.hpp"
#include "nnstreamer/tensor_consumer.hpp"
#include "nnstreamer/nnstreamer_appsink_extractor.hpp"
#include "nn_decoder/vision_decoder.hpp"
#include "ros_publisher/ros_publisher.hpp"

#include "common.hpp"

/**
 * @class SegmentationNode
 * @brief ROS 2 node that publishes semantic segmentation results.
 *
 * This node:
 *  - Runs a GStreamer pipeline with DeepLabV3
 *  - Extracts tensor outputs via appsink
 *  - Decodes segmentation masks
 *  - Publishes RGB segmentation images
 */
class SegmentationNode :
    public rclcpp::Node,
    public vision::TensorConsumer
{
public:
    /**
     * @brief Construct a new SegmentationNode
     *
     *  - Declare and read parameters
     *  - Build pipeline
     *  - Setup extractor
     *  - Start pipeline
     */
    explicit SegmentationNode();

    /**
     * @brief Destructor
     */
    ~SegmentationNode() override;

    /**
     * @brief Tensor callback
     *
     * Called when NN produces new tensor output.
     *
     * @param frame NN output tensor
     */
    void onTensorFrame(const vision::TensorFrame& frame) override;

private:

    // =========================================================
    // GStreamer / NNStreamer pipeline
    // =========================================================

    GstPipelineImx pipeline_;  ///< GStreamer pipeline wrapper

    // Decoder
    std::unique_ptr<vision::VisionDecoder> decoder_;

    // =========================================================
    // NN output extractor
    // =========================================================

    std::unique_ptr<vision::NNStreamerAppSinkExtractor> extractor_;

    // =========================================================
    // ROS publisher
    // =========================================================

    std::unique_ptr<vision::ROSPublisher> rosPublisher_;

    // =========================================================
    // Parameters
    // =========================================================

    vision::SegmentationConfig segConfig_;
};
