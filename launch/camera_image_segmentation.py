#!/usr/bin/env python3
"""
Launch file for camera + semantic segmentation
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
        # Segmentation Arguments
        # ============================================================
        DeclareLaunchArgument(
            'model_path',
            default_value='deeplabv3_mnv2_pascal_quant.tflite',
            description='Path to TFLite segmentation model'
        ),
        DeclareLaunchArgument(
            'segmentation_backend',
            default_value='CPU',
            description='Segmentation backend: NPU or CPU'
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
        # Semantic Segmentation Node
        # ============================================================
        Node(
            package='imx_smart_vision',
            executable='segmentation_node',
            name='segmentation_node',
            output='screen',
            parameters=[{
                'backend': LaunchConfiguration('segmentation_backend'),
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
