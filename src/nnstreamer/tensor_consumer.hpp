/**
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file tensor_consumer.hpp
 *
 * This file defines an abstract interface used by application components
 * (ROS nodes, perception modules etc.) that want to
 * consume the output of a neural network pipeline.
 *
 */

#pragma once
#include "tensor_frame.hpp"

namespace vision {

/**
 * Generic interface for anything that wants to consume NN output.
 *
 * Each task (detection, face, etc.)
 * implements this interface and interprets tensors as it wants.
 */
class TensorConsumer {
public:
    virtual ~TensorConsumer() = default;

    /**
     * Called whenever the NN produces a new output frame.
     */
    virtual void onTensorFrame(
        const TensorFrame& frame) = 0;
};
} // namespace vision
