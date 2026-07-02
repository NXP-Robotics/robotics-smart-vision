/** 
 * Copyright 2026 NXP
 * 
 * MIT License
 * Copyright (c) 2021 Christian Rauch
 * 
 * Copyright 2019 Bold Hearts
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License. 
 * 
 * @file camera_node.hpp
 * @brief ROS 2 camera node supporting both V4L2 and libcamera backends.
 */

#pragma once

#include <atomic>
#include <condition_variable> // for multi-threading
#include <linux/videodev2.h>
#include <memory>
#include <mutex> // for multi-threading
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "camera_publisher/camera_publisher.hpp"
#include <libcamera/libcamera.h>

enum class CameraBackend { V4L2, LIBCAMERA };

class CameraNode : public rclcpp::Node {
public:
  CameraNode();
  ~CameraNode();

private:
  bool initCamera();
  bool initV4L2Camera();
  bool initLibCamera();
  void cleanup();
  void cleanupV4L2();
  void cleanupLibCamera();
  void captureLoop();
  void captureLoopV4L2();
  void captureLoopLibCamera();

  // libcamera callbacks
  void requestComplete(libcamera::Request *request);
  void processRequest(libcamera::Request *request);

  // ROS2 camera node parameters
  std::string camera_device_;
  std::string camera_frame_id_;
  int cam_width_;
  int cam_height_;
  int framerate_;
  std::string pixel_format_str_;
  CameraBackend backend_;

  // Camera publisher
  std::unique_ptr<vision::CameraPublisher> camera_publisher_;

  // V4L2 members
  int fd_;
  struct v4l2_format format_;
  uint32_t pixel_format_;
  struct Buffer {
    void *start;
    size_t length;
  };
  std::vector<Buffer> buffers_;

  // libcamera members
  std::unique_ptr<libcamera::CameraManager> camera_manager_;
  std::shared_ptr<libcamera::Camera> camera_;
  std::unique_ptr<libcamera::CameraConfiguration> config_;
  std::unique_ptr<libcamera::FrameBufferAllocator> allocator_;
  std::vector<std::unique_ptr<libcamera::Request>> requests_;
  libcamera::Stream *stream_;

  // ============================================================
  // Add buffer mapping storage
  // ============================================================
  struct BufferInfo {
    void *data;
    size_t size;
  };
  std::unordered_map<const libcamera::FrameBuffer *, BufferInfo>
      buffer_mappings_;

  // ============================================================
  // Multi-threading for libcamera
  // ============================================================
  std::vector<std::thread> processing_threads_;
  std::unordered_map<const libcamera::Request *, std::mutex> request_mutexes_;
  std::unordered_map<const libcamera::Request *, std::condition_variable>
      request_cvs_;
  std::unordered_map<const libcamera::Request *, bool> request_ready_;
  // ============================================================

  // Thread control
  std::thread capture_thread_;
  std::atomic<bool> canceled_;
};