/**
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "vision_result.hpp"
#include "vision_types.hpp"
#include "tensor_frame.hpp"

namespace vision {

class VisionDecoder {
public:
    VisionResult decodeDetection(const TensorFrame& frame, const DetectionConfig& detectionCfg, int camWidth, int camHeight);
    VisionResult decodeDepth(const TensorFrame& frame, const DepthEstimationConfig& config);
    VisionResult decodeSegmentation(const TensorFrame& frame, const SegmentationConfig& config);
};

}
