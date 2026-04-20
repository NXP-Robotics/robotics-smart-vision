/**
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file object_detection_node.hpp
 * @brief ROS 2 node for object detection using GStreamer/NNStreamer.
 */

#pragma once

#include <memory>

#include <rclcpp/rclcpp.hpp>
#include <vision_msgs/msg/detection2_d_array.hpp>

// Generic NN output handling
#include "nnstreamer/tensor_frame.hpp"
#include "nnstreamer/tensor_consumer.hpp"
#include "nnstreamer/nnstreamer_appsink_extractor.hpp"
#include "nn_decoder/vision_decoder.hpp"

#include "ros_publisher/ros_publisher.hpp"

// NXP GStreamer helpers
#include "common.hpp"

/**
 * @class ObjectDetectionNode
 * @brief ROS 2 node that publishes object detection results.
 *
 * This node implements the TensorConsumer interface and receives
 * NN output tensors from an appsink-based extractor.
 */
class ObjectDetectionNode :
    public rclcpp::Node,
    public vision::TensorConsumer {
    public:
    /**
     * @brief Construct a new ObjectDetectionNode
     *
     * The constructor:
     *  - Declares and reads ROS parameters
     *  - Builds the NNStreamer pipeline
     *  - Attaches an appsink for NN output
     *  - Starts the pipeline
     */
    explicit ObjectDetectionNode();

    /**
     * @brief Destructor
     *
     * Stops the pipeline and releases resources.
     */
    ~ObjectDetectionNode() override;

    /**
     * @brief TensorConsumer callback
     *
     * This method is called whenever the NN produces a new output frame.
     * The implementation converts tensor data into Detection2DArray
     * and publishes it to ROS.
     *
     * @param frame Generic tensor output frame
     */
    void onTensorFrame(const vision::TensorFrame& frame) override;

    private:
    // ------------------------------------------------------------------
    // GStreamer / NNStreamer pipeline components
    // ------------------------------------------------------------------

    GstPipelineImx pipeline_;   ///< GStreamer pipeline wrapper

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

    /// Publisher for object detections
    std::unique_ptr<vision::ROSPublisher> rosPublisher_;

    // ------------------------------------------------------------------
    // Parameters
    // ------------------------------------------------------------------
    vision::DetectionConfig detConfig_;

    // Camera / image parameters

    /// Camera/image width (used for scaling detections)
    int camWidth;

    /// Camera/image height (used for scaling detections)
    int camHeight;
};
