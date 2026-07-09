# imx_smart_vision

## Introduction

ROS 2 computer vision package for NXP i.MX platforms. It provides camera acquisition, image processing and AI-based perception nodes using GStreamer, NNStreamer, and hardware AI accelerators.

## Features

- Camera acquisition
  - V4L2
  - libcamera
- Vision ML nodes:
  - Object Detection (YOLOv8)
  - Monocular Depth Estimation (MiDaS)
  - Semantic Segmentation (DeepLabV3)
- CPU and NPU inference support
- GStreamer and NNStreamer integration
- ROS 2 standard message types and publishers 
- Model parameters configuration through YAML files
- Runtime parameters override through ROS 2 launch arguments


## Supported Hardware:

### Boards:

- NXP i.MX 8M Plus FRDM boards
- NXP i.MX 8M Plus EVK boards
- NXP i.MX 95 EVK boards
- NXP i.MX 95 FRDM boards

### Cameras:

- OS08A20 EXPI
- OS08A20 miniSAS
- USB cameras

## End-to-End Pipeline

```text

+----------------+
|  Camera node   |
+----------------+

        |  (/image_raw sensor_msgs:: Image)
        v
        
+----------------+    +---------------------+    +--------------+    +---------+
| ros_gst_bridge | -> | Image Preprocessing | -> | ML Inference | -> | Appsink |
+----------------+    +---------------------+    +--------------+    +---------+

                                                                          |
                                                                          v

                                                      +------------------------------+    +-----------------------+    +----------------+
                                                      | NNStreamer Appsink Extractor | -> | Tensor/Image Consumer | -> | Vision Decoder |
                                                      +------------------------------+    +-----------------------+    +----------------+

                                                                                                                                |
                                                                                                                                v

                                                                                                                        +---------------+
                                                                                                                        | ROS Publisher |
                                                                                                                        +---------------+
                                                                                                                                
                                                                                                                                |
                                                                                                                                v
                                                                                                                                
                                                                                                                    +------------------------+       
                                                                                                                    | ROS Topics:            |
                                                                                                                    |   - detections         |
                                                                                                                    |   - depth/image        |
                                                                                                                    |   - segmentation/image |     
                                                                                                                    +------------------------+
```

## Build

### Using colcon

To build the package using colcon build, the ros-imx-smart-vision workspace must be available on the target. 
In addition, the nxp-nnstreamer-examples repository must be copied to the following location: /root/nxp-nnstreamer-examples

```bash
$ colcon build --packages-select imx_smart_vision --cmake-args -DBUILD_TESTING=OFF -DNNSTREAMER_EXAMPLES_SRC=/root/nxp-nnstreamer-examples
$ source install/setup.bash
```

This command builds and installs the imx_smart_vision package into the workspace install/ directory. 
The generated ROS 2 node executables are located under: install/imx_smart_vision/lib/imx_smart_vision/
After sourcing install/setup.bash, the installed nodes can be launched and executed using standard ROS 2 commands.

### Robotics Edge Platform Image

`imx_smart_vision` is included in the Robotics Edge Platform full image.

## Configuration

Default parameters are provided through YAML configuration files installed under:

```text
share/imx_smart_vision/config
```

Parameters can be overridden at runtime using standard ROS 2 launch arguments.

## Download models

The AI models required for inference are not included in the repository. The models must be downloaded with [download_models.py](./downloads/download_models.py) python script.<br>
To generate the models, execute the following commands:<br>
*NOTE: Compatible python versions are `3.10` to `3.12`*
```bash
# Create virtual environment and download requirements
$ python3 -m venv download_env
$ source download_env/bin/activate
$ cd <path-to-imx_smart_vision>/downloads
$ python3 -m pip install -r requirements.txt

# Execute download script
$ python3 download_models.py
```

Models will be generated in the `downloads/models` directory (created by the download script) and should be copied to the target board.

## Launch Files

### Object Detection

```bash
$ ros2 launch imx_smart_vision camera_object_detection.launch.py
```

### Monocular Depth Estimation

```bash
$ ros2 launch imx_smart_vision camera_depth_estimation.launch.py
```

### Semantic Segmentation

```bash
$ ros2 launch imx_smart_vision camera_image_segmentation.launch.py
```

## Demo Behavior

Each launch file automatically starts:

- Camera node
- `ros_gst_bridge`
- Corresponding AI perception node

Available launch files:

- `camera_object_detection.launch.py`
- `camera_depth_estimation.launch.py`
- `camera_image_segmentation.launch.py`

## Published Topics

### Camera

- Topic: `/image_raw`
- Message Type: `sensor_msgs/msg/Image`

### Camera Information

- Topic: `/camera_info`
- Message Type: `sensor_msgs/msg/CameraInfo`

### Object Detection

- Topic: `/detections`
- Message Type: `vision_msgs/msg/Detection2DArray`

### Monocular Depth Estimation

- Topic: `/depth/image`
- Message Type: `sensor_msgs/msg/Image`

### Semantic Segmentation

- Topic: `/segmentation/image`
- Message Type: `sensor_msgs/msg/Image`

## Runtime Parameter Override

Example:

```bash
$ ros2 launch imx_smart_vision camera_object_detection.launch.py \
  backend:=NPU \
  camera_device:=/dev/video3 \
  model_path:=/opt/models/yolov8n_full_integer_quant.tflite
```

## Deployment

`imx_smart_vision` is included in the Robotics Edge Platform full image.

Installed directories:

```text
share/imx_smart_vision/launch
share/imx_smart_vision/config
```

## Visualization

ROS topics can be visualized locally on the target or remotely from a development PC using RViz.

Start RViz:

```bash
rviz2
```

Add an **Image** display and select one of the following topics:

- **Camera**
  - `/image_raw`

- **Monocular Depth Estimation**
  - `/depth/image`

- **Semantic Segmentation**
  - `/segmentation/image`

Object detection results are published on:

```text
/detections
```

### Example: Monocular Depth Estimation

1. Launch the depth estimation demo on the target.

```bash
$ ros2 launch imx_smart_vision camera_depth_estimation.launch.py
```

2. Start RViz on the development PC.

```bash
$ rviz2
```

3. Add an **Image** display and select:

```text
/depth/image
```

The generated depth map should appear in RViz and update in real time.

Example output:

<p align="center">
  <img src="./docs/images/depth_estimation_rviz.png" alt="Depth estimation in RViz" width="500">
</p>

> Ensure the target and development PC are connected to the same ROS 2 network and use the same `ROS_DOMAIN_ID`.

Example: On both target and host PC run:

```bash
$ export ROS_DOMAIN_ID=10
```

## License

This project is licensed under the `BSD-3-Clause` License - see the [LICENSE](./LICENSE) file for details.<br>
License information regarding images used for quantization can be found in [MEDIA_LICENSES.txt](./LICENSES/MEDIA_LICENSES.txt).