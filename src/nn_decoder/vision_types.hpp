/**
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <vector>
#include <string>
#include <cstdint>

namespace vision {

enum class TensorType {
    INT8,
    UINT8,
    FLOAT32
};

enum class VisionType {
    UNKNOWN,
    DETECTION,
    DEPTH_ESTIMATION,
    SEGMENTATION
};

struct Detection {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    float score = 0.0f;
    int classId = -1;
};

/**
 * Depth Map representation
 *
 * Stores a dense depth image with its spatial dimensions.
 */
struct DepthMap
{
    int width  = 0;
    int height = 0;

    std::vector<float> data;

    bool isValid() const {
        return width > 0 &&
                height > 0 &&
                data.size() == static_cast<size_t>(width * height);
    }
};

/*
 * YOLOv8 Configuration
 *
 * Defines all model-dependent parameters used by the decoder.
 * These values typically come from YAML / ROS parameters.
 */
struct DetectionConfig {
    int numBoxes = 0;
    int numClasses = 0;

    float scale = 0.0f;
    float confThreshold = 0.0f;

    int inputWidth = 0;
    int inputHeight = 0;

    int zeroPoint = 0;

    vision::TensorType inputTensorType = vision::TensorType::UINT8;
    vision::TensorType outputTensorType = vision::TensorType::INT8;

    bool isValid() const {
        return numBoxes > 0 &&
                numClasses > 0 &&
                inputWidth > 0 &&
                inputHeight > 0;
    }
};


struct SegmentationData {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgb;
    std::vector<int> mask;
};

/**
 * Depth Estimation Model Configuration
 *
 * Defines model-dependent parameters used for depth decoding.
 * These values are typically loaded from YAML / ROS parameters.
 */
struct DepthEstimationConfig
{
    int inputWidth  = 0;
    int inputHeight = 0;

    float minDepth = 0.0f;   // optional (for clipping)
    float maxDepth = 0.0f;   // optional

    bool isValid() const {
        return inputWidth > 0 &&
                inputHeight > 0;
    }
};

struct SegmentationConfig {
    int inputWidth  = 0;
    int inputHeight = 0;

    int numClasses  = 0;

    bool isValid() const {
        return inputWidth  > 0 &&
                inputHeight > 0 &&
                numClasses  > 0;
    }
};

}
