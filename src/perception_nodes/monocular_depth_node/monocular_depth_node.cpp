/**
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file monocular_depth_node.cpp
 * @brief ROS 2 node for monocular depth estimation using GStreamer/NNStreamer.
 *
 * This node:
 *  - Runs a GStreamer pipeline and extracts depth tensors.
 *  - Converts tensor outputs into depth images.
 *  - Publishes depth maps as ROS2 Image messages.
 *  - Supports ROS image topic subscription, camera, or video file input.
 */
#include "monocular_depth_node.hpp"

#include <cstring>

// ============================================================
// Constructor
// ============================================================

MonocularDepthNode::MonocularDepthNode()
: Node("monocular_depth")
{
    RCLCPP_INFO(get_logger(), "Starting MonocularDepthNode");

    //----------------------------------------------------------
    // Declare ROS parameters
    //----------------------------------------------------------

    // Default model config
    this->declare_parameter("inputWidth", 256);
    this->declare_parameter("inputHeight", 256);
    this->declare_parameter("minDepth", 0.0);
    this->declare_parameter("maxDepth", 10.0);

    depthEstimationConfig_.inputWidth  = this->get_parameter("inputWidth").as_int();
    depthEstimationConfig_.inputHeight = this->get_parameter("inputHeight").as_int();
    depthEstimationConfig_.minDepth = this->get_parameter("minDepth").as_double();
    depthEstimationConfig_.maxDepth = this->get_parameter("maxDepth").as_double();

    this->declare_parameter<std::string>("backend", "CPU");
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

    std::string backend   = get_parameter("backend").as_string();
    std::string norm      = get_parameter("normalization").as_string();
    std::string camDevice = get_parameter("camera_device").as_string();
    std::string videoPath = get_parameter("video_file").as_string();
    std::string modelPath = get_parameter("model_path").as_string();

    int framerate = get_parameter("cam.framerate").as_int();

    // ----------------------------------------------------------
    // Determine input source
    // ----------------------------------------------------------
    bool use_ros_image = !options.rosImageTopic.empty();
    bool use_camera = options.videoPath.empty() && !use_ros_image;

    //----------------------------------------------------------
    // Pipeline - Input Source
    //----------------------------------------------------------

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
            .format         = "",
            .framerate      = options.framerate,
        };

        GstCameraImx camera(camOpt);
        camera.addCameraToPipeline(pipeline_);
    } else {
        RCLCPP_INFO(get_logger(), "Using video file: %s", options.videoPath.c_str());

        GstVideoFileImx video(options.videoPath, false);
        video.addVideoToPipeline(pipeline_);
    }

    //----------------------------------------------------------
    // Queue
    //----------------------------------------------------------

    GstQueueOptions nnQueue = {
        .queueName     = "nn-thread",
        .maxSizeBuffer = 2,
        .leakType      = (use_camera || use_ros_image)
        ? GstQueueLeaky::downstream
            : GstQueueLeaky::no,
    };

    pipeline_.addQueue(nnQueue);

    //----------------------------------------------------------
    // Inference
    //----------------------------------------------------------

    TFliteModelInfos model(options.modelPath, options.backend, options.norm);
    model.addInferenceToPipeline(pipeline_, "depth_filter");

    //----------------------------------------------------------
    // Appsink + extractor
    //----------------------------------------------------------


    pipeline_.addToPipeline(
        " appsink name=nn_out emit-signals=true sync=false max-buffers=1 drop=true"
    );

    pipeline_.parse(nullptr);

    // Get appsink
    GstElement* appsink =
        gst_bin_get_by_name(
            GST_BIN(pipeline_.getAppData().gstPipeline),
            "nn_out");

    if (!appsink) {
        RCLCPP_FATAL(get_logger(), "appsink nn_out not found");
        throw std::runtime_error("appsink not found");
    }

    extractor_ =
        std::make_unique<vision::NNStreamerAppSinkExtractor>(
            appsink,
            this);

    rosPublisher_ = std::make_unique<vision::ROSPublisher>(
        this,
        "depth",
        "depth_estimation");

    //----------------------------------------------------------
    // Run
    //----------------------------------------------------------

    pipeline_.run();
    
    RCLCPP_INFO(get_logger(), "NNStreamer pipeline running");
}

MonocularDepthNode::~MonocularDepthNode()
{
    RCLCPP_INFO(get_logger(), "Stopping MonocularDepthNode");
    pipeline_.freeData();
}

// ============================================================
// Tensor callback
// ============================================================

void MonocularDepthNode::onTensorFrame(
    const vision::TensorFrame& frame)
{
    // decoder
    vision::VisionResult depthData =
        decoder_->decodeDepth(frame, depthEstimationConfig_);

    rosPublisher_->publish(
        depthData, "depth_estimation");
}

// ============================================================
// ROS 2 main
// ============================================================
int main(int argc, char **argv)
{
    gst_init(&argc, &argv);
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<MonocularDepthNode>());
    rclcpp::shutdown();
    return 0;
}
