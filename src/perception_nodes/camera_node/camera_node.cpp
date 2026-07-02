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
 * @file camera_node.cpp
 * @brief ROS 2 camera node using V4L2 and libcamera backends.
 * This node:
 *  - Runs a camera node that uses os08a20/USB cameras
 *  - Publishes captured raw data and camera info in ROS2 topics.
 */

#include <fcntl.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <cstring>
#include <stdexcept>

#include "camera_node.hpp"
#include "common.hpp"
#include "camera_publisher/camera_publisher.hpp"
#include <sensor_msgs/image_encodings.hpp>

// ============================================================
// Camera ROS 2 Node
// ============================================================

CameraNode::CameraNode()
    // Enable intra-process communication
    : Node("camera_node", rclcpp::NodeOptions().use_intra_process_comms(true)),
      fd_(-1), stream_(nullptr), canceled_(false) {
  // TODO: all the log info to be rmvd
  RCLCPP_INFO(get_logger(), "Starting CameraNode");

  // Declare the ROS2 node parameters
  std::string backend_str = declare_parameter("backend", "v4l2");
  camera_device_ = declare_parameter("camera_device", "/dev/video61");
  camera_frame_id_ = declare_parameter("camera_frame_id", "camera");
  pixel_format_str_ = declare_parameter("pixel_format", "YUYV");
  cam_width_ = declare_parameter("cam.width", 640);
  cam_height_ = declare_parameter("cam.height", 480);
  framerate_ = declare_parameter("cam.framerate", 30);

  // Determine the backend
  if (backend_str == "libcamera") {
    backend_ = CameraBackend::LIBCAMERA;
    RCLCPP_INFO(get_logger(), "Using libcamera backend");
    
    // Set libcamera environment variables for OS08a20
    setenv("LIBCAMERA_PIPELINES_MATCH_LIST", "nxp/neo,imx8-isi,uvcvideo", 1);
    setenv("CAMERA_BACKEND", "libcamera", 1);
    setenv("CAMERA_DEVICE", "/base/soc/bus@42000000/i2c@42540000/os08a20_mipi@36", 1);
    
    RCLCPP_INFO(get_logger(), "Libcamera environment configured for OS08a20");
  } else {
    backend_ = CameraBackend::V4L2;
    RCLCPP_INFO(get_logger(), "Using V4L2 backend");
  }
  
  // Convert pixel format for V4L2
  if (backend_ == CameraBackend::V4L2) {
    if (pixel_format_str_.size() != 4) {
      RCLCPP_ERROR(get_logger(), "Pixel format must be 4 characters for V4L2");
      throw std::runtime_error("Invalid pixel format");
    }
    pixel_format_ = v4l2_fourcc(pixel_format_str_[0], pixel_format_str_[1],
                                pixel_format_str_[2], pixel_format_str_[3]);
  }

  RCLCPP_INFO(get_logger(), "Backend: %s, Device: %s", 
              backend_str.c_str(), camera_device_.c_str());
  RCLCPP_INFO(get_logger(), "Config: %dx%d @ %d fps, format: %s", 
              cam_width_, cam_height_, framerate_, pixel_format_str_.c_str());

  // Create publisher
  camera_publisher_ = std::make_unique<vision::CameraPublisher>(
      this, "image_raw", camera_frame_id_);

  // Initialize camera
  if (!initCamera()) {
    throw std::runtime_error("Failed to initialize camera");
  }

  // Start capture thread
  capture_thread_ = std::thread(&CameraNode::captureLoop, this);

  RCLCPP_INFO(get_logger(), "Camera node ready");
}


// ============================================================
// Destructor: to stop the cam hread from runnning in a loop
// ============================================================

CameraNode::~CameraNode() {
  RCLCPP_INFO(get_logger(), "Stopping camera");

  canceled_.store(true);
  for (auto &[req, cv] : request_cvs_) {
    cv.notify_all();
  }

  for (auto &thread : processing_threads_) {
    if (thread.joinable()) {
      thread.join();
    }
  }

  if (!processing_threads_.empty()) {
    RCLCPP_INFO(get_logger(), "All %zu processing threads stopped",
                processing_threads_.size());
  }

  if (capture_thread_.joinable()) {
    capture_thread_.join();
  }

  cleanup();
}

// ============================================================
// Initialize Camera
// ============================================================

bool CameraNode::initCamera() {
  if (backend_ == CameraBackend::LIBCAMERA) {
    return initLibCamera();
  } else {
    return initV4L2Camera();
  }
}

// ============================================================
// Initialize V4L2 Camera
// ============================================================

bool CameraNode::initV4L2Camera() {
  fd_ = open(camera_device_.c_str(), O_RDWR);
  if (fd_ < 0) {
    RCLCPP_ERROR(get_logger(), "Cannot open %s: %s", camera_device_.c_str(),
                 strerror(errno));
    return false;
  }

  // Set format
  memset(&format_, 0, sizeof(format_));
  format_.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  format_.fmt.pix.width = cam_width_;
  format_.fmt.pix.height = cam_height_;
  format_.fmt.pix.pixelformat = pixel_format_;
  format_.fmt.pix.field = V4L2_FIELD_NONE;

  if (ioctl(fd_, VIDIOC_S_FMT, &format_) < 0) {
    RCLCPP_ERROR(get_logger(), "Cannot set format: %s", strerror(errno));
    cleanupV4L2();
    return false;
  }

  // Set framerate
  struct v4l2_streamparm parm;
  memset(&parm, 0, sizeof(parm));
  parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  parm.parm.capture.timeperframe.numerator = 1;
  parm.parm.capture.timeperframe.denominator = framerate_;
  ioctl(fd_, VIDIOC_S_PARM, &parm);

  // Request buffers
  struct v4l2_requestbuffers req;
  memset(&req, 0, sizeof(req));
  req.count = 4;
  req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  req.memory = V4L2_MEMORY_MMAP;

  if (ioctl(fd_, VIDIOC_REQBUFS, &req) < 0) {
    RCLCPP_ERROR(get_logger(), "Cannot request buffers: %s", strerror(errno));
    cleanupV4L2();
    return false;
  }

  // Map buffers
  buffers_.resize(req.count);
  for (size_t i = 0; i < req.count; ++i) {
    struct v4l2_buffer buf;
    memset(&buf, 0, sizeof(buf));
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;
    buf.index = i;

    if (ioctl(fd_, VIDIOC_QUERYBUF, &buf) < 0) {
      RCLCPP_ERROR(get_logger(), "Cannot query buffer: %s", strerror(errno));
      cleanupV4L2();
      return false;
    }

    buffers_[i].length = buf.length;
    buffers_[i].start = mmap(NULL, buf.length, PROT_READ | PROT_WRITE,
                             MAP_SHARED, fd_, buf.m.offset);

    if (buffers_[i].start == MAP_FAILED) {
      RCLCPP_ERROR(get_logger(), "Cannot map buffer: %s", strerror(errno));
      cleanupV4L2();
      return false;
    }
  }

  // Queue all buffers
  for (size_t i = 0; i < buffers_.size(); ++i) {
    struct v4l2_buffer buf;
    memset(&buf, 0, sizeof(buf));
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;
    buf.index = i;

    if (ioctl(fd_, VIDIOC_QBUF, &buf) < 0) {
      RCLCPP_ERROR(get_logger(), "Cannot queue buffer: %s", strerror(errno));
      cleanupV4L2();
      return false;
    }
  }

  // Start capture
  enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  if (ioctl(fd_, VIDIOC_STREAMON, &type) < 0) {
    RCLCPP_ERROR(get_logger(), "Cannot start streaming: %s", strerror(errno));
    cleanupV4L2();
    return false;
  }

  RCLCPP_INFO(get_logger(), "V4L2 camera initialized: %dx%d, %zu buffers",
              format_.fmt.pix.width, format_.fmt.pix.height, buffers_.size());

  return true;
}

// ============================================================
// Initialize libcamera node
// ============================================================

bool CameraNode::initLibCamera() {
  // Create camera manager
  camera_manager_ = std::make_unique<libcamera::CameraManager>();
  int ret = camera_manager_->start();
  if (ret) {
    RCLCPP_ERROR(get_logger(), "Failed to start camera manager: %s",
                 strerror(-ret));
    return false;
  }

  // Get camera
  if (camera_manager_->cameras().empty()) {
    RCLCPP_ERROR(get_logger(), "No cameras available");
    return false;
  }

  camera_ = camera_manager_->cameras()[0];
  if (camera_->acquire()) {
    RCLCPP_ERROR(get_logger(), "Failed to acquire camera");
    return false;
  }

  RCLCPP_INFO(get_logger(), "Using camera: %s", camera_->id().c_str());

  // Generate configuration
  config_ =
      camera_->generateConfiguration({libcamera::StreamRole::StillCapture});

  if (!config_) {
    RCLCPP_ERROR(get_logger(), "Failed to generate configuration");
    return false;
  }

  // Configure stream
  libcamera::StreamConfiguration &streamConfig = config_->at(0);
  streamConfig.size.width = cam_width_;
  streamConfig.size.height = cam_height_;

  // Request processed format
  if (pixel_format_str_ == "YUYV") {
    streamConfig.pixelFormat = libcamera::formats::YUYV;
  } else if (pixel_format_str_ == "RGB888") {
    streamConfig.pixelFormat = libcamera::formats::RGB888;
  } else {
    RCLCPP_INFO(get_logger(), "Using default format (YUYV)");
    streamConfig.pixelFormat = libcamera::formats::YUYV;
  }

  // Validate configuration
  libcamera::CameraConfiguration::Status validation = config_->validate();

  if (validation == libcamera::CameraConfiguration::Invalid) {
    RCLCPP_ERROR(get_logger(), "Camera configuration is invalid");
    return false;
  }

  if (validation == libcamera::CameraConfiguration::Adjusted) {
    RCLCPP_WARN(get_logger(), "Configuration adjusted to: %dx%d, format: %s",
                streamConfig.size.width, streamConfig.size.height,
                streamConfig.pixelFormat.toString().c_str());
  } else {
    RCLCPP_INFO(get_logger(), "Configuration: %dx%d, format: %s",
                streamConfig.size.width, streamConfig.size.height,
                streamConfig.pixelFormat.toString().c_str());
  }

  // Apply configuration
  if (camera_->configure(config_.get()) < 0) {
    RCLCPP_ERROR(get_logger(), "Failed to configure camera");
    return false;
  }

  // Allocate buffers
  allocator_ = std::make_unique<libcamera::FrameBufferAllocator>(camera_);
  stream_ = streamConfig.stream();

  if (allocator_->allocate(stream_) < 0) {
    RCLCPP_ERROR(get_logger(), "Failed to allocate buffers");
    return false;
  }

  const size_t num_buffers = allocator_->buffers(stream_).size();
  RCLCPP_INFO(get_logger(), "Allocated %zu buffers", num_buffers);
  // ============================================================
  // Map all buffers at once
  // ============================================================

  for (unsigned int i = 0; i < num_buffers; ++i) {
    const std::unique_ptr<libcamera::FrameBuffer> &buffer =
        allocator_->buffers(stream_)[i];

    // Calculate total buffer size from all planes
    size_t buffer_length = 0;
    int fd = -1;

    for (const libcamera::FrameBuffer::Plane &plane : buffer->planes()) {
      // Validate plane offset
      if (plane.offset == libcamera::FrameBuffer::Plane::kInvalidOffset) {
        RCLCPP_ERROR(get_logger(), "Invalid plane offset for buffer %u", i);
        cleanupLibCamera();
        return false;
      }

      // Calculate total buffer length
      buffer_length =
          std::max<size_t>(buffer_length, plane.offset + plane.length);

      // Validate file descriptor
      if (!plane.fd.isValid()) {
        RCLCPP_ERROR(get_logger(), "Invalid file descriptor for buffer %u", i);
        cleanupLibCamera();
        return false;
      }

      // Check that all planes use the same file descriptor
      if (fd == -1) {
        fd = plane.fd.get();
      } else if (fd != plane.fd.get()) {
        RCLCPP_ERROR(get_logger(),
                     "Plane file descriptors differ for buffer %u", i);
        cleanupLibCamera();
        return false;
      }
    }

    // Map buffer ONCE during initialization
    void *data = mmap(nullptr, buffer_length, PROT_READ, MAP_SHARED, fd, 0);
    if (data == MAP_FAILED) {
      RCLCPP_ERROR(get_logger(),
                   "mmap failed for buffer %u (fd=%d, size=%zu): %s", i, fd,
                   buffer_length, strerror(errno));
      cleanupLibCamera();
      return false;
    }

    // Store mapping for reuse
    buffer_mappings_[buffer.get()] = {data, buffer_length};

    RCLCPP_DEBUG(get_logger(),
                 "Mapped buffer %u: ptr=%p, fd=%d, size=%zu bytes", i, data, fd,
                 buffer_length);
  }

  RCLCPP_INFO(get_logger(), "Successfully mapped %zu buffers",
              buffer_mappings_.size());
  // ============================================================
  // Create requests
  // ============================================================

  for (unsigned int i = 0; i < num_buffers; ++i) {
    std::unique_ptr<libcamera::Request> request = camera_->createRequest();
    if (!request) {
      RCLCPP_ERROR(get_logger(), "Failed to create request %u", i);
      cleanupLibCamera();
      return false;
    }

    const std::unique_ptr<libcamera::FrameBuffer> &buffer =
        allocator_->buffers(stream_)[i];

    if (request->addBuffer(stream_, buffer.get()) < 0) {
      RCLCPP_ERROR(get_logger(), "Failed to add buffer %u to request", i);
      cleanupLibCamera();
      return false;
    }

    requests_.push_back(std::move(request));
  }

  RCLCPP_INFO(get_logger(), "Created %zu requests", requests_.size());

  // ============================================================
  // Create one processing thread per request
  // ============================================================
  RCLCPP_INFO(get_logger(), "Creating %zu processing threads...",
              requests_.size());

  for (auto &request : requests_) {
    // Initialize synchronization primitives in-place
    request_mutexes_[request.get()];
    request_cvs_[request.get()];
    request_ready_[request.get()] = false;

    // Create processing thread
    processing_threads_.emplace_back(&CameraNode::processRequest, this,
                                     request.get());
  }

  RCLCPP_INFO(get_logger(), "Created %zu processing threads",
              processing_threads_.size());

  // Set up request completed callback
  camera_->requestCompleted.connect(this, &CameraNode::requestComplete);

  // Start camera
  if (camera_->start()) {
    RCLCPP_ERROR(get_logger(), "Failed to start camera");
    cleanupLibCamera();
    return false;
  }

  RCLCPP_INFO(get_logger(), "Camera started successfully");

  // Queue all requests
  for (auto &request : requests_) {
    if (camera_->queueRequest(request.get()) < 0) {
      RCLCPP_ERROR(get_logger(), "Failed to queue request");
      cleanupLibCamera();
      return false;
    }
  }

  RCLCPP_INFO(get_logger(), "libcamera started successfully");
  return true;
}

// ============================================================
// Cleanup
// ============================================================

void CameraNode::cleanup() {
  if (backend_ == CameraBackend::LIBCAMERA) {
    cleanupLibCamera();
  } else {
    cleanupV4L2();
  }
}

// ============================================================
// Cleanup V4L2
// ============================================================

void CameraNode::cleanupV4L2() {
  if (fd_ >= 0) {
    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ioctl(fd_, VIDIOC_STREAMOFF, &type);
  }

  // Unmap buffers
  for (auto &buf : buffers_) {
    if (buf.start != MAP_FAILED) {
      munmap(buf.start, buf.length);
    }
  }
  buffers_.clear();

  // Close device
  if (fd_ >= 0) {
    close(fd_);
    fd_ = -1;
  }
}

// ============================================================
// Cleanup libcamera
// ============================================================

void CameraNode::cleanupLibCamera() {
  if (camera_) {
    camera_->stop();
    camera_->release();
    camera_.reset();
  }

  // ============================================================
  // Unmap all buffers
  // ============================================================
  for (const auto &[buffer, info] : buffer_mappings_) {
    if (munmap(info.data, info.size) == -1) {
      RCLCPP_ERROR(get_logger(), "munmap failed: %s", strerror(errno));
    }
  }
  buffer_mappings_.clear();
  // Clear threading
  request_mutexes_.clear();
  request_cvs_.clear();
  request_ready_.clear();

  requests_.clear();
  allocator_.reset();
  config_.reset();

  if (camera_manager_) {
    camera_manager_->stop();
    camera_manager_.reset();

  }
}

// ============================================================
// Capture Loop
// ============================================================

void CameraNode::captureLoop() {
  if (backend_ == CameraBackend::LIBCAMERA) {
    captureLoopLibCamera();
  } else {
    captureLoopV4L2();
  }
}

// ============================================================
// Capture Loop V4L2
// ============================================================

void CameraNode::captureLoopV4L2() {
  RCLCPP_INFO(get_logger(), "V4L2 capture loop started");

  while (rclcpp::ok() && !canceled_.load()) {

    // Dequeue buffer
    struct v4l2_buffer buf;
    memset(&buf, 0, sizeof(buf));
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;

    if (ioctl(fd_, VIDIOC_DQBUF, &buf) < 0) {
      if (errno != EAGAIN) {
        RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), 1000,
                              "Dequeue failed: %s", strerror(errno));
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      continue;
    }

    // Create image message
    auto img = std::make_unique<sensor_msgs::msg::Image>();
    img->width = format_.fmt.pix.width;
    img->height = format_.fmt.pix.height;

    // Set encoding
    if (format_.fmt.pix.pixelformat == V4L2_PIX_FMT_YUYV) {
      img->encoding = sensor_msgs::image_encodings::YUV422_YUY2;
      img->step = img->width * 2;
    } else if (format_.fmt.pix.pixelformat == V4L2_PIX_FMT_UYVY) {
      img->encoding = sensor_msgs::image_encodings::YUV422;
      img->step = img->width * 2;
    } else if (format_.fmt.pix.pixelformat == V4L2_PIX_FMT_GREY) {
      img->encoding = sensor_msgs::image_encodings::MONO8;
      img->step = img->width;
    } else if (format_.fmt.pix.pixelformat == V4L2_PIX_FMT_RGB24) {
      img->encoding = sensor_msgs::image_encodings::RGB8;
      img->step = img->width * 3;
    } else {
      img->encoding = "unknown";
      img->step = format_.fmt.pix.bytesperline;
    }

    // Copy data
    auto *data = static_cast<uint8_t *>(buffers_[buf.index].start);
    img->data.assign(data, data + buf.bytesused);

    // Requeue buffer
    if (ioctl(fd_, VIDIOC_QBUF, &buf) < 0) {
      RCLCPP_ERROR(get_logger(), "Requeue failed: %s", strerror(errno));
    }

    // Publish via camera publisher
    camera_publisher_->publish(std::move(img));
  }

  RCLCPP_INFO(get_logger(), "V4L2 capture loop ended");
}

// ============================================================
// Capture Loop libcamera
// ============================================================

void CameraNode::captureLoopLibCamera() {
  RCLCPP_INFO(get_logger(), "libcamera capture loop started");

  while (rclcpp::ok() && !canceled_.load()) {
    // Processing happens in dedicated threads
    // This thread just keeps the node alive
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

  RCLCPP_INFO(get_logger(), "libcamera capture loop ended");
}

// ============================================================
// Request Complete Callback (libcamera)
// ============================================================

void CameraNode::requestComplete(libcamera::Request *request) {
  if (request->status() == libcamera::Request::RequestCancelled) {
    return;
  }

  // Processing happens in dedicated thread
  {
    std::lock_guard<std::mutex> lock(request_mutexes_.at(request));
    request_ready_[request] = true;
  }
  request_cvs_.at(request).notify_one();
}

// ============================================================
// Processing Thread
// ============================================================

void CameraNode::processRequest(libcamera::Request *request) {
  RCLCPP_DEBUG(get_logger(), "Processing thread started for request %p",
               static_cast<void *>(request));

  while (rclcpp::ok() && !canceled_.load()) {
    // Wait for request to be ready
    {
      std::unique_lock<std::mutex> lock(request_mutexes_.at(request));
      request_cvs_.at(request).wait(lock, [this, request] {
        return request_ready_[request] || canceled_.load();
      });

      if (canceled_.load()) {
        RCLCPP_DEBUG(get_logger(), "Processing thread exiting for request %p",
                     static_cast<void *>(request));
        return;
      }

      request_ready_[request] = false;
    }

    // Process the request
    libcamera::FrameBuffer *buffer = request->buffers().begin()->second;

    // Use pre-mapped buffer
    auto it = buffer_mappings_.find(buffer);
    if (it == buffer_mappings_.end()) {
      RCLCPP_ERROR(get_logger(), "Buffer not found in mappings!");
      request->reuse(libcamera::Request::ReuseBuffers);
      camera_->queueRequest(request);
      continue;
    }

    const BufferInfo &buf_info = it->second;

    // Calculate actual bytes used from metadata
    const libcamera::FrameMetadata &metadata = buffer->metadata();
    size_t bytesused = 0;
    for (const libcamera::FrameMetadata::Plane &plane : metadata.planes()) {
      bytesused += plane.bytesused;
    }

    // Validate bytesused
    if (bytesused > buf_info.size) {
      RCLCPP_ERROR(get_logger(), "Bytes used (%zu) exceeds buffer size (%zu)",
                   bytesused, buf_info.size);
      request->reuse(libcamera::Request::ReuseBuffers);
      camera_->queueRequest(request);
      continue;
    }

    // Get stream configuration
    const libcamera::StreamConfiguration &cfg = config_->at(0);

    // Create image message
    auto img = std::make_unique<sensor_msgs::msg::Image>();
    img->width = cfg.size.width;
    img->height = cfg.size.height;
    img->step = cfg.stride;
    img->is_bigendian = (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__);

    // Set encoding based on pixel format
    if (cfg.pixelFormat == libcamera::formats::YUYV) {
      img->encoding = sensor_msgs::image_encodings::YUV422_YUY2;
    } else if (cfg.pixelFormat == libcamera::formats::UYVY) {
      img->encoding = sensor_msgs::image_encodings::YUV422;
    } else if (cfg.pixelFormat == libcamera::formats::RGB888) {
      img->encoding = sensor_msgs::image_encodings::RGB8;
    } else if (cfg.pixelFormat == libcamera::formats::BGR888) {
      img->encoding = sensor_msgs::image_encodings::BGR8;
    } else {
      RCLCPP_WARN_ONCE(get_logger(), "Unknown pixel format: %s",
                       cfg.pixelFormat.toString().c_str());
      img->encoding = "unknown";
    }

    // Copy data from pre-mapped buffer
    auto *src = static_cast<uint8_t *>(buf_info.data);
    img->data.resize(buf_info.size);
    memcpy(img->data.data(), src, buf_info.size);

    // Publish
    camera_publisher_->publish(std::move(img));

    // Requeue request
    request->reuse(libcamera::Request::ReuseBuffers);
    camera_->queueRequest(request);
  }
  RCLCPP_DEBUG(get_logger(), "Processing thread ended for request %p",
               static_cast<void *>(request));
}

// ============================================================
// ROS 2 main
// ============================================================
int main(int argc, char **argv) {
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<CameraNode>());
  rclcpp::shutdown();
  return 0;
}