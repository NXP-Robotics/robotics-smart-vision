/**
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <vector>
#include <string>

namespace vision {

enum class TensorType {
    INT8,
    UINT8,
    FLOAT32
};

enum class VisionType {
    DETECTION
};

struct Detection {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    float score = 0.0f;
    int classId = -1;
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

}
