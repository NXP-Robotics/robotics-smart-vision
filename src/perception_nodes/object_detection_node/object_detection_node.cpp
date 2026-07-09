/**
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file object_detection_node.cpp
 * @brief ROS 2 node for object detection using GStreamer/NNStreamer.
 *
 * This node:
 *  - Runs a GStreamer pipeline, decodes tensor outputs.
 *  - Publishes detection results to ROS2 topics using modular components.
 *  - Supports ROS image topic subscription, camera, or video file input.
 */

#include <iostream>
#include <algorithm>
#include <filesystem>

#include <memory>
#include <fstream>

#include "object_detection_node.hpp"

constexpr auto kInferenceFramework = "tensorflow-lite";

constexpr const char* kNpuDelegateLibVX =
    "custom=Delegate:External,ExtDelegateLib:libvx_delegate.so";

constexpr const char* kNpuDelegateNeutron =
    "custom=Delegate:External,ExtDelegateLib:libneutron_delegate.so";

constexpr const char* kCpuDelegate =
    "custom=Delegate:XNNPACK,NumThreads:";

// ============================================================
// Object Detection ROS 2 Node
// ============================================================

ObjectDetectionNode::ObjectDetectionNode()
: Node("object_detection")
{
    RCLCPP_INFO(get_logger(), "Starting ObjectDetectionNode");

    // ----------------------------------------------------------
    // Declare ROS parameters
    // ----------------------------------------------------------
    this->declare_parameter<std::string>("backend", "NPU");
    this->declare_parameter<std::string>("normalization", "none");
    this->declare_parameter<std::string>("camera_device", "/dev/video0");
    this->declare_parameter<std::string>("video_file", "");
    this->declare_parameter<std::string>("model_path", "");
    this->declare_parameter<std::string>("ros_image_topic", "");

    this->declare_parameter<int>("cam.width", 640);
    this->declare_parameter<int>("cam.height", 480);
    this->declare_parameter<int>("cam.framerate", 30);

    typedef struct {
        std::filesystem::path camDevice;
        std::filesystem::path videoPath;
        std::filesystem::path modelPath;
        std::string backend;
        std::string norm;
        std::string rosImageTopic;
        int camWidth;
        int camHeight;
        int framerate;
    } ParserOptions;

    // ----------------------------------------------------------
    // Read parameters into options structure
    // ----------------------------------------------------------
    ParserOptions options;
    options.backend       = get_parameter("backend").as_string();
    options.norm          = get_parameter("normalization").as_string();
    options.camDevice     = get_parameter("camera_device").as_string();
    options.videoPath     = get_parameter("video_file").as_string();
    options.modelPath     = get_parameter("model_path").as_string();
    options.rosImageTopic = get_parameter("ros_image_topic").as_string();
    options.camWidth      = get_parameter("cam.width").as_int();
    options.camHeight     = get_parameter("cam.height").as_int();
    options.framerate     = get_parameter("cam.framerate").as_int();

    camWidth  = options.camWidth;
    camHeight = options.camHeight;

    decoder_ = std::make_unique<vision::VisionDecoder>();
    this->declare_parameter("numBoxes", 8400);
    this->declare_parameter("numClasses", 80);
    this->declare_parameter("scale", 0.0039063);
    this->declare_parameter("confThreshold", 0.25);
    this->declare_parameter("inputWidth", 640);
    this->declare_parameter("inputHeight", 640);
    this->declare_parameter("zeroPoint", 128);
    this->declare_parameter("inputTensorType", "int8");
    this->declare_parameter("outputTensorType", "int8");

    detConfig_.numBoxes = this->get_parameter("numBoxes").as_int();
    detConfig_.numClasses = this->get_parameter("numClasses").as_int();
    detConfig_.scale = this->get_parameter("scale").as_double();
    detConfig_.confThreshold = this->get_parameter("confThreshold").as_double();
    detConfig_.inputWidth = this->get_parameter("inputWidth").as_int();
    detConfig_.inputHeight = this->get_parameter("inputHeight").as_int();
    detConfig_.zeroPoint = this->get_parameter("zeroPoint").as_int();

    // ----------------------------------------------------------
    // Tensor Type Configuration
    // ----------------------------------------------------------
    std::string inputTypeStr  = this->get_parameter("inputTensorType").as_string();
    std::string outputTypeStr = this->get_parameter("outputTensorType").as_string();

    if (inputTypeStr == "uint8") {
        detConfig_.inputTensorType = vision::TensorType::UINT8;
    } else if (inputTypeStr == "int8") {
        detConfig_.inputTensorType = vision::TensorType::INT8;
    } else {
        throw std::runtime_error("Invalid input_tensor_type: " + inputTypeStr);
    }

    if (outputTypeStr == "int8") {
        detConfig_.outputTensorType = vision::TensorType::INT8;
    } else {
        throw std::runtime_error("Invalid output_tensor_type: " + outputTypeStr);
    }

    if (options.camWidth < detConfig_.inputWidth ||
        options.camHeight < detConfig_.inputHeight)
    {
        throw std::runtime_error(
            "Camera resolution must be greater than or equal to "
            "the model input resolution when using imxvideoconvert_ocl");
    }

    // ----------------------------------------------------------
    // Build NNStreamer / GStreamer pipeline
    // ----------------------------------------------------------
    bool use_ros_image = !options.rosImageTopic.empty();
    bool use_camera = options.videoPath.empty() && !use_ros_image;

    if (use_ros_image) {
        // Use rosimagesrc from ros-gst-bridge
        RCLCPP_INFO(get_logger(), "Using ROS image source from topic: %s", 
                    options.rosImageTopic.c_str());
        
        std::string ros_src = "rosimagesrc ros-topic=" + options.rosImageTopic + " ";
        ros_src += "ros-name=rosimagesrc0 ! ";
        // Accept ANY format from rosimagesrc, then convert
        ros_src += "videoconvert ! ";
        // VVP-945 workaround: convert upstream frames to RGBA
        ros_src += "video/x-raw,format=RGBA ! ";
        
        pipeline_.addToPipeline(ros_src);
        
    } else if (use_camera) {
        RCLCPP_INFO(get_logger(), "Using camera device: %s", options.camDevice.c_str());
        
        CameraOptions camOpt = {
            .cameraDevice   = options.camDevice,
            .gstName        = "cam_src",
            .width          = options.camWidth,
            .height         = options.camHeight,
            .horizontalFlip = false,
            .format         = "RGBA",
            .framerate      = options.framerate,
        };

        GstCameraImx camera(camOpt);
        camera.addCameraToPipeline(pipeline_);
    } else {
        RCLCPP_INFO(get_logger(), "Using video file: %s", options.videoPath.c_str());
        GstVideoFileImx video(options.videoPath, false);
        video.addVideoToPipeline(pipeline_);
    }

    if (detConfig_.inputTensorType == vision::TensorType::INT8) {
        GstVideoImx video;

        std::string convert_str =
            "imxvideoconvert_ocl ! video/x-raw,"
            "width=" + std::to_string(detConfig_.inputWidth) +
            ",height=" + std::to_string(detConfig_.inputHeight) +
            ",format=RGB ! ";

        pipeline_.addToPipeline(convert_str);

        pipeline_.addToPipeline("tensor_converter ! ");
        pipeline_.addToPipeline("tensor_transform mode=arithmetic option=typecast:int16,add:-128 ! ");
        pipeline_.addToPipeline("tensor_transform mode=typecast option=int8 ! ");
    }

    // Check model file path
    if (options.modelPath.empty()) {
        throw std::runtime_error("Model path is empty");
    }

    if (!std::filesystem::exists(options.modelPath)) {
        throw std::runtime_error(
            "Model file does not exist: " +
            options.modelPath.string());
    }

    std::string tf =
        "tensor_filter framework=" +
        std::string(kInferenceFramework) +
        " model=" +
        options.modelPath.string() + " ";

    // backend (CPU vs NPU)
    if (options.backend == "NPU") {
        imx::Imx imx{};
        if (imx.isIMX8()) {
            tf += kNpuDelegateLibVX;
        } else if (imx.isIMX95()) {
            tf += kNpuDelegateNeutron;
        } else {
            throw std::runtime_error("No NPU acceleration supported");
        }
        tf += " ";
    } else {
        tf += kCpuDelegate;
        tf += std::to_string(std::thread::hardware_concurrency());
        tf += " ";
    }

    tf += "name=detection_filter ! ";

    pipeline_.addToPipeline(tf);

    pipeline_.addToPipeline(
        " appsink name=nn_out emit-signals=true sync=false max-buffers=1 drop=true"
    );

    // ----------------------------------------------------------
    // Parse pipeline
    // ----------------------------------------------------------
    pipeline_.parse(nullptr);

    GstElement* appsink =
        gst_bin_get_by_name(
            GST_BIN(pipeline_.getAppData().gstPipeline),
            "nn_out");

    if (!appsink) {
        RCLCPP_FATAL(get_logger(), "appsink nn_out not found");
        throw std::runtime_error("appsink not found");
    }

    extractor_ = std::make_unique<vision::NNStreamerAppSinkExtractor>(
        appsink,
        this   // ObjectDetectionNode is the TensorConsumer
    );

    rosPublisher_ = std::make_unique<vision::ROSPublisher>(
        this,
        "detections",
        "detection");

    // ----------------------------------------------------------
    // Run pipeline
    // ----------------------------------------------------------
    pipeline_.run();

    RCLCPP_INFO(
        get_logger(),
        "Appsink-based NN output extractor registered"
    );

    RCLCPP_INFO(get_logger(), "NNStreamer pipeline running");
}

ObjectDetectionNode:: ~ObjectDetectionNode()
{
    RCLCPP_INFO(get_logger(), "Stopping ObjectDetectionNode");
    pipeline_.freeData();
}

// ============================================================
// TensorConsumer implementation
// ============================================================
void ObjectDetectionNode::onTensorFrame(
    const vision::TensorFrame& frame)
{
    // decoder
    vision::VisionResult result =
        decoder_->decodeDetection(frame, detConfig_, camWidth, camHeight);

    //------------------------------------------------------
    // Publish via ROSPublisher
    //------------------------------------------------------
    rosPublisher_->publish(result, "detection");
}
// ============================================================
// ROS 2 main
// ============================================================
int main(int argc, char **argv)
{
    gst_init(&argc, &argv);
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<ObjectDetectionNode>());
    rclcpp::shutdown();
    return 0;
}
