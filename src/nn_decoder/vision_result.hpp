/**
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "vision_types.hpp"

namespace vision {

struct VisionResult {
    VisionType type = VisionType::UNKNOWN;

    // Detection 
    std::vector<Detection> detections;

    // Depth estimation
    DepthMap depth;

    // Semantic segmentation data
    SegmentationData segmentation;
};

}
