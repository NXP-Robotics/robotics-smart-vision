/**
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file nnstreamer_appsink_extractor.hpp
 * @brief Generic NNStreamer appsink-based tensor/image extractor.
 *
 */
#pragma once
#include <gst/app/gstappsink.h>
#include "tensor_consumer.hpp"

namespace vision {

/**
 * This class:
 * - connects to an appsink element in the GStreamer pipeline
 * - extracts output data (tensor or image(TODO)) from pipeline buffers
 * - forwards generic data frames to the appropriate consumer interface(TODO add image consumer)

 */
class NNStreamerAppSinkExtractor {
public:
    /**
     * @param appsink  Pointer to the appsink element in the pipeline
     * @param consumer Object that wants to receive tensor frames
     */
    NNStreamerAppSinkExtractor(
        GstElement* appsink,
        TensorConsumer* consumer);

private:
    /**
     * Static adapter required by GStreamer signal system
     */
    static GstFlowReturn onNewSample(
        GstAppSink* sink,
        gpointer user_data);

    /**
     * Actual handler executed when appsink gets a new buffer
     */
    GstFlowReturn handleSample(GstAppSink* sink);

    GstElement* appsink_;        // appsink element (pipeline boundary)
    TensorConsumer* consumer_;   // who receives the tensor frame
};

} // namespace vision
