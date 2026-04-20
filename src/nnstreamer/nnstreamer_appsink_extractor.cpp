/**
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * @file nnstreamer_appsink_extractor.cpp
 * @brief Implementation of the NNStreamer appsink extractor.
 *
 * This class provides a reusable bridge between an NNStreamer GStreamer pipeline
 * and application-level C++ code.
 */

#include "nnstreamer_appsink_extractor.hpp"
#include <gst/gst.h>

namespace vision {

/**
 * Constructor:
 * - stores references
 * - connects appsink "new-sample" signal
 */
NNStreamerAppSinkExtractor::NNStreamerAppSinkExtractor(
    GstElement* appsink,
    TensorConsumer* consumer)
    : appsink_(appsink),
    consumer_(consumer)
{
    // Tell appsink to call us every time a new result arrives
    g_signal_connect(
        appsink_,
        "new-sample",
        G_CALLBACK(&NNStreamerAppSinkExtractor::onNewSample),
        this);
}

/**
 * Static trampoline required by GStreamer (C API → C++)
 */
GstFlowReturn NNStreamerAppSinkExtractor::onNewSample(
    GstAppSink* sink,
    gpointer user_data)
{
    return static_cast<NNStreamerAppSinkExtractor*>(
        user_data)->handleSample(sink);
}

/**
 * This runs in a GStreamer streaming thread.
 * We ONLY extract data and forward it — no ROS calls here.
 */
GstFlowReturn NNStreamerAppSinkExtractor::handleSample(
    GstAppSink* sink)
{
    GstSample *sample = gst_app_sink_pull_sample(sink);
    if (!sample)
        return GST_FLOW_OK;

    GstBuffer *buffer = gst_sample_get_buffer(sample);
    if (!buffer) {
        GST_WARNING_OBJECT(
            sink,
            "Received sample with null buffer");
        gst_sample_unref(sample);
        return GST_FLOW_OK;
    }

    GstMapInfo map;
    if (!gst_buffer_map(buffer, &map, GST_MAP_READ)) {
        GST_WARNING_OBJECT(
            sink,
            "Failed to map GstBuffer (size=%" G_GSIZE_FORMAT ")",
            gst_buffer_get_size(buffer));
        gst_sample_unref(sample);
        return GST_FLOW_OK;
    }

    // map.data   → raw tensor output
    // map.size   → total tensor bytes

    TensorFrame frame;
    frame.timestamp_ns = gst_util_get_timestamp();

    // SIMPLE RAW BUFFER ONLY
    frame.data = map.data;
    frame.size = map.size;

    consumer_->onTensorFrame(frame);

    gst_buffer_unmap(buffer, &map);
    gst_sample_unref(sample);
    return GST_FLOW_OK;
}

} // namespace vision
