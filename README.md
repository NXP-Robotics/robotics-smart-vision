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

- NXP i.MX 8M Plus EVK / FRDM boards
- NXP i.MX 95 EVK / FRDM boards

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

The AI models required for inference are **not included** in the repository and must be downloaded with [download_models.py](./downloads/download_models.py) python script.<br>
To generate the models, execute the following commands:<br>
*NOTE: Compatible python versions are `3.10` to `3.12`*
```bash
# Create a virtual environment and download requirements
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


| Topic | Message Type | Published by |
|---|---|---|
| `/image_raw` | `sensor_msgs/msg/Image` | Camera node |
| `/camera_info` | `sensor_msgs/msg/CameraInfo` | Camera node |
| `/detections` | `vision_msgs/msg/Detection2DArray` | Object detection node |
| `/depth/image` | `sensor_msgs/msg/Image` | Depth estimation node |
| `/segmentation/image` | `sensor_msgs/msg/Image` | Semantic segmentation node |

---

## Runtime Parameter Override
Parameters can be overridden at launch time as `key:=value` pairs.




### Example: Object Detection on the i.MX 95 EVK/FRDM board using NPU with OS08A20 camera:

```bash
$ ros2 launch imx_smart_vision camera_object_detection.launch.py \
  camera_backend:=libcamera \
  backend:=NPU \
  model_path:=/opt/models/yolov8n_full_integer_quant_neutron.tflite
```

### Example: Depth Estimation on the i.MX 8M Plus EVK/FRDM board using CPU with USB camera

```bash
$ ros2 launch imx_smart_vision camera_depth_estimation.launch.py \
  camera_device:=/dev/video61 \
  camera_backend:=v4l2 \
  depth_backend:=CPU \
  model_path:=/path/to/models/midas_2_1_small_quant_uint8_float32.tflite
```
*NOTE: The `_neutron` variant is compiled for the i.MX 95 Neutron NPU only and will not run on CPUs or other NPU accelerators.*

## Deployment

`imx_smart_vision` is included in the Robotics Edge Platform full image.

Installed directories:

```text
share/imx_smart_vision/launch
share/imx_smart_vision/config
```

## Visualization

ROS topics can be visualized locally on the target board or remotely from a development PC using RViz.

**Step 1:** Ensure the target and development PC share the same ROS 2 network and domain ID.

```bash
# Run this on both the target board and the development PC
$ export ROS_DOMAIN_ID=10
```

**Step 2:** Launch a pipeline on the target board (example: depth estimation).

```bash
ros2 launch imx_smart_vision camera_depth_estimation.launch.py
```

**Step 3:** Start RViz2 on the development PC.

```bash
rviz2
```

**Step 4:** In RViz2, click **Add** > **By topic** and select the topic you want to display.

| Pipeline | Topic to add |
|---|---|
| Camera feed | `/image_raw` |
| Depth estimation | `/depth/image` |
| Segmentation | `/segmentation/image` |
| Object detection | `/detections` |

**Example: Depth estimation output in RViz2**

<p align="center">
  <img src="./docs/images/depth_estimation_rviz.png" alt="Depth estimation in RViz" width="500">
</p>

---

## License

This project is licensed under the `BSD-3-Clause` License - see the [LICENSE](./LICENSE) file for details.<br>
License information regarding images used for quantization can be found in [LICENSES/MEDIA_LICENSES.txt](./LICENSES/MEDIA_LICENSES.txt).