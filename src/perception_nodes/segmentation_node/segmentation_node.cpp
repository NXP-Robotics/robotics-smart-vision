/**
 * Copyright 2026
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file segmentation_node.cpp
 * @brief ROS 2 node for semantic segmentation.
 */

#include "segmentation_node.hpp"

#include <cstring>

// ============================================================
// Constructor
// ============================================================

SegmentationNode::SegmentationNode()
: Node("segmentation_node")
{
    RCLCPP_INFO(get_logger(), "Starting SegmentationNode");

    //----------------------------------------------------------
    // Config params
    //----------------------------------------------------------

    this->declare_parameter("inputWidth", 513);
    this->declare_parameter("inputHeight", 513);
    this->declare_parameter("numClasses", 21);

    segConfig_.inputWidth  = this->get_parameter("inputWidth").as_int();
    segConfig_.inputHeight = this->get_parameter("inputHeight").as_int();
    segConfig_.numClasses  = this->get_parameter("numClasses").as_int();

    if (!segConfig_.isValid()) {
        throw std::runtime_error("Invalid SegmentationConfig");
    }

    //----------------------------------------------------------
    // Common parameters (same as depth node)
    //----------------------------------------------------------

    this->declare_parameter<std::string>("backend", "CPU");
    this->declare_parameter<std::string>("normalization", "none");
    this->declare_parameter<std::string>("camera_device", "/dev/video0");
    this->declare_parameter<std::string>("video_file", "");
    this->declare_parameter<std::string>("model_path", "");
    this->declare_parameter<std::string>("ros_image_topic", "");

    this->declare_parameter<int>("cam.width", 640);
    this->declare_parameter<int>("cam.height", 480);
    this->declare_parameter<int>("cam.framerate", 30);

    //----------------------------------------------------------
    // Parse params
    //----------------------------------------------------------

    typedef struct {
        std::filesystem::path camDevice;
        std::filesystem::path videoPath;
        std::filesystem::path modelPath;
        std::string rosImageTopic;
        std::string backend;
        std::string norm;
        int camWidth;
        int camHeight;
        int framerate;
    } ParserOptions;

    ParserOptions options;

    options.backend   = get_parameter("backend").as_string();
    options.norm      = get_parameter("normalization").as_string();
    options.camDevice = get_parameter("camera_device").as_string();
    options.videoPath = get_parameter("video_file").as_string();
    options.modelPath = get_parameter("model_path").as_string();
    options.rosImageTopic = get_parameter("ros_image_topic").as_string();
    options.camWidth  = get_parameter("cam.width").as_int();
    options.camHeight = get_parameter("cam.height").as_int();
    options.framerate = get_parameter("cam.framerate").as_int();

    // ----------------------------------------------------------
    // Determine input source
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

    TFliteModelInfos model(options.modelPath,
                           options.backend,
                           options.norm);

    model.addInferenceToPipeline(pipeline_, "seg_filter");

    //----------------------------------------------------------
    // Appsink
    //----------------------------------------------------------

    pipeline_.addToPipeline(
            "appsink name=nn_out emit-signals=true sync=false max-buffers=1 drop=true");

    pipeline_.parse(nullptr);

    //----------------------------------------------------------
    // Get appsink
    //----------------------------------------------------------

    GstElement* appsink =
            gst_bin_get_by_name(
                    GST_BIN(pipeline_.getAppData().gstPipeline),
                    "nn_out");

    if (!appsink) {
        RCLCPP_FATAL(get_logger(), "appsink nn_out not found");
        throw std::runtime_error("appsink not found");
    }

    //----------------------------------------------------------
    // Extractor
    //----------------------------------------------------------

    extractor_ = std::make_unique<vision::NNStreamerAppSinkExtractor>(
            appsink,
            this);

    //----------------------------------------------------------
    // Decoder
    //----------------------------------------------------------

    decoder_ = std::make_unique<vision::VisionDecoder>();

    //----------------------------------------------------------
    // ROS publisher
    //----------------------------------------------------------

    rosPublisher_ = std::make_unique<vision::ROSPublisher>(
            this,
            "segmentation",
            "segmentation");

    //----------------------------------------------------------
    // Run pipeline
    //----------------------------------------------------------

    pipeline_.run();
}

SegmentationNode::~SegmentationNode()
{
    RCLCPP_INFO(get_logger(), "Stopping SegmentationNode");
}

// ============================================================
// Callback
// ============================================================

void SegmentationNode::onTensorFrame(
        const vision::TensorFrame& frame)
{
    vision::VisionResult segData =
            decoder_->decodeSegmentation(frame, segConfig_);

    rosPublisher_->publish(segData, "segmentation");
}

// ============================================================
// main
// ============================================================

int main(int argc, char **argv)
{
    gst_init(&argc, &argv);
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<SegmentationNode>());
    rclcpp::shutdown();
    return 0;
}
