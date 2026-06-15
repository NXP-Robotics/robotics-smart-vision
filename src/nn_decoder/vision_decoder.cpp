/*
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * vision_decoder.cpp
 *
 * Description:
 *   Implementation of VisionDecoder.
 *
 * Currently supports:
 *   - Object detection.
 * Input:
 *   TensorFrame containing raw NN output (int8 quantized)
 *
 * Output:
 *   VisionResult containing filtered output.
 */

#include "nn_decoder/vision_decoder.hpp"
#include "nn_decoder/nms.hpp"

#include <cmath>
#include <vector>
#include <cstring>
#include <algorithm>
#include <stdexcept>

namespace vision {

// ======================================================
// Helper function
// ======================================================

/*
 * Sigmoid function (unused for now but kept for future models)
 */
inline float sigmoid(float x)
{
    return 1.0f / (1.0f + std::exp(-x));
}


// ======================================================
// Detection Decoder
// ======================================================

VisionResult VisionDecoder::decodeDetection(const TensorFrame& frame, const DetectionConfig& detectionCfg, int camWidth, int camHeight)
{
    VisionResult result;

    if (detectionCfg.outputTensorType != TensorType::INT8)
    {
        throw std::runtime_error("Only INT8 output is supported");
    }

    //------------------------------------------------------
    // Object detection model parameters
    //------------------------------------------------------
    const int numBoxes   = detectionCfg.numBoxes;
    const int numClasses = detectionCfg.numClasses;

    // Scale factor for int8 → float conversion
    const float scale = detectionCfg.scale;

    // Confidence threshold
    const float confThreshold = detectionCfg.confThreshold;

    //------------------------------------------------------
    // Input tensor (int8)
    //------------------------------------------------------

    const int8_t* data = reinterpret_cast<const int8_t*>(frame.data);

    std::vector<DetectedObject> dets;
    dets.reserve(numBoxes);

    //------------------------------------------------------
    // Decode all candidate boxes
    //------------------------------------------------------

    for (int i = 0; i < numBoxes; i++) {
        //--------------------------------------------------
        // Decode bounding box (cx, cy, w, h)
        //--------------------------------------------------

        float cx = scale * (data[0 * numBoxes + i] + detectionCfg.zeroPoint);
        float cy = scale * (data[1 * numBoxes + i] + detectionCfg.zeroPoint);
        float w  = scale * (data[2 * numBoxes + i] + detectionCfg.zeroPoint);
        float h  = scale * (data[3 * numBoxes + i] + detectionCfg.zeroPoint);

        //--------------------------------------------------
        // Find best class score
        //--------------------------------------------------

        int bestClass = -1;
        float bestScore = 0.0f;

        for (int c = 0; c < numClasses; c++) {
            float score = scale * (data[(4 + c) * numBoxes + i] + detectionCfg.zeroPoint);

            if (score > bestScore) {
                bestScore = score;
                bestClass = c;
            }
        }

        //--------------------------------------------------
        // Apply confidence threshold
        //--------------------------------------------------
        if (bestScore < confThreshold)
            continue;

        //--------------------------------------------------
        // Convert to source coordinates
        //--------------------------------------------------

        float x = (cx - 0.5f * w) * camWidth;
        float y = (cy - 0.5f * h) * camHeight;

        float width  = w * camWidth;
        float height = h * camHeight;

        //--------------------------------------------------
        // Store detection
        //--------------------------------------------------

        DetectedObject d;
        d.valid = true;

        d.x = static_cast<int>(x);
        d.y = static_cast<int>(y);
        d.width  = static_cast<int>(width);
        d.height = static_cast<int>(height);

        d.classId = bestClass;
        d.prob = bestScore;

        dets.push_back(d);
    }

    //------------------------------------------------------
    // Apply Non-Maximum Suppression (NMS)
    //------------------------------------------------------

    nms(dets);

    //------------------------------------------------------
    // Convert to VisionResult
    //------------------------------------------------------

    result.detections.clear();

    for (const auto& d : dets) {
        if (!d.valid)
            continue;

        Detection out;

        out.x = d.x;
        out.y = d.y;
        out.w = d.width;
        out.h = d.height;

        out.classId = d.classId;
        out.score = d.prob;

        result.detections.push_back(out);
    }

    return result;
}

VisionResult VisionDecoder::decodeDepth(
        const TensorFrame& frame,
        const DepthEstimationConfig& config)
{
    VisionResult result;

    const int width  = config.inputWidth;
    const int height = config.inputHeight;

    if (!config.isValid()) {
        throw std::runtime_error("Invalid DepthConfig");
    }

    if (!frame.data || frame.size == 0) {
        throw std::runtime_error("Invalid tensor frame");
    }

    const float* input =
            reinterpret_cast<const float*>(frame.data);

    size_t size = width * height;

    result.type   = VisionType::DEPTH_ESTIMATION;
    result.depth.width  = width;
    result.depth.height = height;

    size_t numElements = frame.size / sizeof(float);

    result.depth.data.resize(numElements);

    std::memcpy(
            result.depth.data.data(),
            input,
            frame.size);


    //--------------------------------------------------
    // Min / Max normalization
    //--------------------------------------------------
    float minVal = result.depth.data[0];
    float maxVal = result.depth.data[0];

    for (size_t i = 1; i < numElements; i++) {
        float v = result.depth.data[i];
        if (v < minVal) minVal = v;
        if (v > maxVal) maxVal = v;
    }

    float range = maxVal - minVal;

    if (range > 1e-6f) {
        float scale = 1.0f / range;

        for (auto& d : result.depth.data) {
            d = (d - minVal) * scale;  // [0,1]
        }
    } else {
        std::fill(result.depth.data.begin(),
                  result.depth.data.end(), 0.0f);
    }

    //--------------------------------------------------
    // Clamp
    //--------------------------------------------------

    if (config.maxDepth > config.minDepth) {
        for (auto& d : result.depth.data) {
            d = std::clamp(d, config.minDepth, config.maxDepth);
        }
    }

    return result;
}

} // namespace vision
