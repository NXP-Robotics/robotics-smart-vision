/**
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file tensor_frame.hpp
 *
 * This file defines lightweight C++ structures used to transport neural network
 * output data from the GStreamer / NNStreamer pipeline to application-level code.
 *
 */

#pragma once
#include <vector>
#include <cstdint>

namespace vision {

/**
 * Represents ONE tensor produced by the neural network.
 */
struct Tensor {
    void* data;                 // Pointer to the raw tensor memory
    size_t size;                // Size in bytes
    std::vector<int> shape;     // Tensor shape (e.g. [1, 300, 300, 3])
};

/**
 * Represents ONE NN inference result for a single frame.
 * This structure is generic and task-agnostic.
 */
struct TensorFrame {
    uint64_t timestamp_ns;      // When this frame was produced
    void* data = nullptr;
    size_t size = 0;
};

} // namespace vision
