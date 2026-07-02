/**
 * Copyright 2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <array>
#include <cstdint>

namespace vision
{

// ============================================================
// COCO labels (YOLOv8)
// ============================================================

constexpr std::array<const char*, 80> CocoLabels = {
        "person", "bicycle", "car", "motorcycle", "airplane", "bus", "train",
        "truck", "boat", "traffic light", "fire hydrant", "stop sign",
        "parking meter", "bench", "bird", "cat", "dog", "horse", "sheep",
        "cow", "elephant", "bear", "zebra", "giraffe", "backpack",
        "umbrella", "handbag", "tie", "suitcase", "frisbee", "skis",
        "snowboard", "sports ball", "kite", "baseball bat",
        "baseball glove", "skateboard", "surfboard", "tennis racket",
        "bottle", "wine glass", "cup", "fork", "knife", "spoon",
        "bowl", "banana", "apple", "sandwich", "orange", "broccoli",
        "carrot", "hot dog", "pizza", "donut", "cake", "chair",
        "couch", "potted plant", "bed", "dining table", "toilet",
        "tv", "laptop", "mouse", "remote", "keyboard", "cell phone",
        "microwave", "oven", "toaster", "sink", "refrigerator",
        "book", "clock", "vase", "scissors", "teddy bear",
        "hair drier", "toothbrush"
};

// ============================================================
// Pascal VOC labels (DeepLabV3)
// ============================================================

constexpr std::array<const char*, 21> VocLabels = {
        "background",
        "aeroplane",
        "bicycle",
        "bird",
        "boat",
        "bottle",
        "bus",
        "car",
        "cat",
        "chair",
        "cow",
        "diningtable",
        "dog",
        "horse",
        "motorbike",
        "person",
        "pottedplant",
        "sheep",
        "sofa",
        "train",
        "tvmonitor"
};

// ============================================================
// Pascal VOC colors (DeepLabV3)
// ============================================================

constexpr std::array<std::array<uint8_t, 3>, 21> VocColors = {{
        {{  0,   0,   0}},   // 0  background     (black)
        {{128,   0,   0}},   // 1  aeroplane      (dark red)
        {{  0, 128,   0}},   // 2  bicycle        (dark green)
        {{128, 128,   0}},   // 3  bird           (olive)
        {{  0,   0, 128}},   // 4  boat           (dark blue)
        {{128,   0, 128}},   // 5  bottle         (purple)
        {{  0, 128, 128}},   // 6  bus            (teal)
        {{128, 128, 128}},   // 7  car            (gray)
        {{ 64,   0,   0}},   // 8  cat            (dark maroon)
        {{192,   0,   0}},   // 9  chair          (red)
        {{ 64, 128,   0}},   // 10 cow            (green-olive)
        {{192, 128,   0}},   // 11 diningtable    (orange)
        {{ 64,   0, 128}},   // 12 dog            (violet)
        {{192,   0, 128}},   // 13 horse          (pink)
        {{ 64, 128, 128}},   // 14 motorbike      (blue-green)
        {{192, 128, 128}},   // 15 person         (light pink)
        {{  0,  64,   0}},   // 16 pottedplant    (dark green)
        {{128,  64,   0}},   // 17 sheep          (brown)
        {{  0, 192,   0}},   // 18 sofa           (bright green)
        {{128, 192,   0}},   // 19 train          (yellow-green)
        {{  0,  64, 128}}    // 20 tvmonitor      (blue)
}};

} // namespace vision
