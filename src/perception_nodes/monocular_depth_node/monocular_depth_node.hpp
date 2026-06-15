/**
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file monocular_depth_node.hpp
 * @brief ROS 2 node for monocular depth estimation using GStreamer/NNStreamer.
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
 * @class MonocularDepthNode
 * @brief ROS 2 node that publishes monocular depth results.
 *
 * This node implements the TensorConsumer interface and receives
 * NN output tensors from an appsink-based extractor.
 */
class MonocularDepthNode :
    public rclcpp::Node,
    public vision::TensorConsumer
{
public:
    /**
     * @brief Construct a new MonocularDepthNode
     *
     * The constructor:
     *  - Declares and reads ROS parameters
     *  - Builds the NNStreamer pipeline
     *  - Attaches an appsink for NN output
     *  - Starts the pipeline
     */
    explicit MonocularDepthNode();

    /**
     * @brief Destructor
     *
     * Stops the pipeline and releases resources.
     */
    ~MonocularDepthNode() override;

    /**
     * @brief TensorConsumer callback
     *
     * This method is called whenever the NN produces a new output frame.
     * The implementation decodes tensor data, converts it into sensor_msgs/Image
     * and publishes it to ROS.
     *
     * @param frame Generic tensor output frame
     */
    void onTensorFrame(const vision::TensorFrame& frame) override;

private:

    // ------------------------------------------------------------------
    // GStreamer / NNStreamer pipeline components
    // ------------------------------------------------------------------
    GstPipelineImx pipeline_; ///< GStreamer pipeline wrapper

    // vision custom decoder
    std::unique_ptr<vision::VisionDecoder> decoder_;

    // ------------------------------------------------------------------
    // NN output to application bridge
    // ------------------------------------------------------------------

    /// Generic appsink-based NN output extractor
    std::unique_ptr<vision::NNStreamerAppSinkExtractor> extractor_;

    // ------------------------------------------------------------------
    // ROS interfaces
    // ------------------------------------------------------------------
    std::unique_ptr<vision::ROSPublisher> rosPublisher_;

    // ------------------------------------------------------------------
    // Parameters
    // ------------------------------------------------------------------
    vision::DepthEstimationConfig depthEstimationConfig_;
};
