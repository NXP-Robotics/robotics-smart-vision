#!/usr/bin/env python3
"""
Launch file for camera + object detection
Supports both USB camera (V4L2) and OS08a20 (libcamera)
Auto-detects i.MX8MP vs i.MX95 platform
"""
import os
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription([
        # ============================================================
        # Camera Arguments
        # ============================================================
        # Please change the default value to your usb camera dev path 
        DeclareLaunchArgument(
            'camera_device',
            default_value='/dev/video61',
            description='Camera device (/dev/video61 for USB, /dev/video3 for OS08a20)'
        ),
        DeclareLaunchArgument(
            'camera_backend',
            default_value='v4l2',
            description='Camera backend: v4l2 (USB) or libcamera (OS08a20)'
        ),
        DeclareLaunchArgument(
            'pixel_format',
            default_value='YUYV',
            description='Pixel format'
        ),
        DeclareLaunchArgument(
            'width',
            default_value='1920',
            description='Camera width'
        ),
        DeclareLaunchArgument(
            'height',
            default_value='1080',
            description='Camera height'
        ),
        DeclareLaunchArgument(
            'framerate',
            default_value='60',
            description='Camera framerate'
        ),
        
        # ============================================================
        # Detection Arguments
        # ============================================================
        DeclareLaunchArgument(
            'model_path',
            default_value='yolov8n_full_integer_quant.tflite',
            description='Path to TFLite model'
        ),
        DeclareLaunchArgument(
            'detection_backend',
            default_value='NPU',
            description='Detection backend: NPU or CPU'
        ),
        
        # ============================================================
        # Camera Node
        # ============================================================
        Node(
            package='imx_smart_vision',
            executable='camera_node',
            name='camera_node',
            output='screen',
            parameters=[{
                'backend': LaunchConfiguration('camera_backend'),
                'camera_device': LaunchConfiguration('camera_device'),
                'pixel_format': LaunchConfiguration('pixel_format'),
                'cam.width': LaunchConfiguration('width'),
                'cam.height': LaunchConfiguration('height'),
                'cam.framerate': LaunchConfiguration('framerate'),
                'camera_frame_id': 'camera',
            }]
        ),
        
        # ============================================================
        # Object Detection Node
        # ============================================================
        Node(
            package='imx_smart_vision',
            executable='object_detection_node',
            name='object_detection_node',
            output='screen',
            parameters=[{
                'backend': LaunchConfiguration('detection_backend'),
                'model_path': LaunchConfiguration('model_path'),
                'ros_image_topic': '/image_raw',
                'camera_device': '',
                'video_file': '',
                'cam.width': LaunchConfiguration('width'),
                'cam.height': LaunchConfiguration('height'),
                'cam.framerate': LaunchConfiguration('framerate'),
            }]
        ),
    ])
