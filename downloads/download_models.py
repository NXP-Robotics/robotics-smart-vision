#!/usr/bin/env python3
#
# Copyright 2026 NXP
# SPDX-License-Identifier: BSD-3-Clause

import os
from pathlib import Path
import tarfile
import urllib.parse
import urllib.request
import zipfile
import subprocess
import shutil
import sys
import tensorflow as tf
import numpy as np
import eiq_neutron_sdk.neutron_converter as nconverter


### Prepare environment variables and paths ###
downloads_dir = os.path.join(str(Path.cwd().parent.absolute()), 'downloads')
samples_dir = os.path.join(downloads_dir, 'quant_samples')
models_dir = os.path.join(downloads_dir, 'models')
Path(models_dir).mkdir(parents=True, exist_ok=True)
tmp_dir = "/tmp/"

#
# General purpose helpers
#

# Download a list of files from urls - returns list of local file paths
def fetch_urls(urls, dest_dir):
    Path(dest_dir).mkdir(parents=True, exist_ok=True)
    files = []
    for url in urls:
        path = urllib.parse.urlparse(url).path
        file = os.path.basename(path)
        dest_file = os.path.join(dest_dir, file)
        print(f"downloading {url} ({dest_file})")
        # wikimedia.org requires user agent
        req = urllib.request.Request(
                  url, data=None,
                  headers= {'User-Agent' : 'download script/0.1'}
              )
        with urllib.request.urlopen(req) as resp:
            with open(dest_file, 'wb') as dest:
                content = resp.read()
                dest.write(content)
                files += [ dest_file ]
    return files

# Download files and tarballs - extract archives when relevant
def fetcher(items):
    for item in items:
        url = item['url']
        dest = item['dest']
        download = fetch_urls([url], dest)[0]
        if download.endswith('.zip'):
            with zipfile.ZipFile(download) as _zip:
                print(f"extracting zip {download}")
                _zip.extractall(path=dest)
        if download.endswith('.tar.gz') or download.endswith('.tgz'):
            with tarfile.open(download) as _tar:
                print(f"extracting tar {download}")
                _tar.extractall(path=dest)

# Function to load and preprocess a single image
def load_and_preprocess_image(path, input_shape):
    image = tf.io.read_file(path)
    image = tf.image.decode_image(image, channels=input_shape[3])
    image = tf.image.resize(image, [input_shape[1], input_shape[2]])
    image = tf.cast(image, tf.float32) / 255.0  # Normalize to [0, 1]
    image = tf.expand_dims(image, axis=0)  # Add batch dimension
    return image

# Representative dataset generator for TFLite quantization
# Use the samples if provided, else generate random ones
def representative_dataset_gen(input_shape, samples_dir=None):
    supported_extensions = {'.jpg', '.jpeg', '.png'}
    if samples_dir and os.path.exists(samples_dir):
        samples_paths = []
        for root, dirs, files in os.walk(samples_dir):
            for file in files:
                # Check if file has a supported image extension
                file_ext = os.path.splitext(file)[1].lower()
                if file_ext in supported_extensions:
                    # Construct absolute file path
                    absolute_path = os.path.abspath(os.path.join(root, file))
                    samples_paths.append(absolute_path)
            if not samples_paths:
                raise ValueError(f"No supported image files found in {samples_dir}. Supported extensions: {supported_extensions}")
        for path in samples_paths:
            image = load_and_preprocess_image(path, input_shape)
            yield [image]
    else:
        for _ in range(100):
            yield [np.random.rand(1, input_shape[1], input_shape[2], 3).astype(np.float32)]

# Resize images from source directory and save to destination directory
def resize_images_to_folder(source_dir, dest_dir, target_size=(640, 640)):
    """
    Resize all images from source_dir to target_size and save to dest_dir.

    Args:
        source_dir: Path to directory containing source images
        dest_dir: Path to directory where resized images will be saved
        target_size: Tuple of (width, height) for resized images

    Returns:
        List of paths to resized images
    """
    Path(dest_dir).mkdir(parents=True, exist_ok=True)

    resized_images = []

    print(f"Resizing images from {source_dir} to {target_size}")

    for root, dirs, files in os.walk(source_dir):
        for file in files:
            file_name, file_ext = os.path.splitext(file)
            new_filename = f"{file_name}_{target_size[0]}x{target_size[1]}{file_ext}"

            source_path = os.path.join(root, file)
            dest_path = os.path.join(dest_dir, new_filename)

            try:
                # Read and decode image
                image = tf.io.read_file(source_path)
                image = tf.image.decode_image(image, channels=3, expand_animations=False)

                # Resize image
                resized_image = tf.image.resize(image, [target_size[1], target_size[0]])
                resized_image = tf.cast(resized_image, tf.uint8)

                # Encode and save
                encoded = tf.image.encode_jpeg(resized_image)

                tf.io.write_file(dest_path, encoded)
                resized_images.append(dest_path)
                print(f"Resized: {file} -> {dest_path}")

            except Exception as e:
                print(f"Error processing {source_path}: {e}")

    print(f"Resized {len(resized_images)} images to {dest_dir}")
    return resized_images

def augment_images(image_paths, dest_dir, augmentations_per_image=25):
    """
    Apply data augmentation to images to generate more samples for quantization.

    Args:
        image_paths: List of paths to source images
        dest_dir: Directory to save augmented images
        augmentations_per_image: Number of augmented versions per image

    Returns:
        List of paths to all augmented images
    """
    Path(dest_dir).mkdir(parents=True, exist_ok=True)

    augmented_images = []

    print(f"Augmenting {len(image_paths)} images with {augmentations_per_image} variations each")

    for img_path in image_paths:
        try:
            # Read image
            image = tf.io.read_file(img_path)
            image = tf.image.decode_image(image, channels=3, expand_animations=False)

            base_name = os.path.splitext(os.path.basename(img_path))[0]

            # Save original
            original_path = os.path.join(dest_dir, f"{base_name}_original.jpg")
            encoded = tf.image.encode_jpeg(image)
            tf.io.write_file(original_path, encoded)
            augmented_images.append(original_path)

            # Generate augmented versions
            for i in range(augmentations_per_image):
                aug_image = tf.identity(image)

                # Random brightness
                aug_image = tf.image.random_brightness(aug_image, max_delta=0.2)

                # Random contrast
                aug_image = tf.image.random_contrast(aug_image, lower=0.8, upper=1.2)

                # Random saturation
                aug_image = tf.image.random_saturation(aug_image, lower=0.8, upper=1.2)

                # Random hue
                aug_image = tf.image.random_hue(aug_image, max_delta=0.1)

                # Random flip left-right
                aug_image = tf.image.random_flip_left_right(aug_image)

                # Random flip up-down (with 30% probability)
                if tf.random.uniform([]) > 0.7:
                    aug_image = tf.image.random_flip_up_down(aug_image)

                # Random crop and resize back
                crop_size = tf.random.uniform([], 0.8, 1.0)
                height = tf.shape(image)[0]
                width = tf.shape(image)[1]
                crop_height = tf.cast(tf.cast(height, tf.float32) * crop_size, tf.int32)
                crop_width = tf.cast(tf.cast(width, tf.float32) * crop_size, tf.int32)
                aug_image = tf.image.random_crop(aug_image, [crop_height, crop_width, 3])
                aug_image = tf.image.resize(aug_image, [height, width])

                # Clip values to valid range
                aug_image = tf.clip_by_value(aug_image, 0, 255)
                aug_image = tf.cast(aug_image, tf.uint8)

                # Save augmented image
                aug_path = os.path.join(dest_dir, f"{base_name}_aug_{i:03d}.jpg")
                encoded = tf.image.encode_jpeg(aug_image)
                tf.io.write_file(aug_path, encoded)
                augmented_images.append(aug_path)

        except Exception as e:
            print(f"Error augmenting {img_path}: {e}")

    print(f"Generated {len(augmented_images)} total images in {dest_dir}")
    return augmented_images

# Invoke TF Converter from frozen graph
def convert_frozen_graph_to_tflite(origin, dest, input_name, output_name, input_shape,
                                   quantize=False, input_type=False, output_type=False, samples_dir=False):
    input_arrays = [input_name] if isinstance(input_name, str) else input_name
    output_arrays = [output_name] if isinstance(output_name, str) else output_name

    converter = tf.compat.v1.lite.TFLiteConverter.from_frozen_graph(
        graph_def_file=origin,
        input_arrays=input_arrays,
        output_arrays=output_arrays,
        input_shapes={input_name: input_shape}
    )
    if quantize:
        converter.post_training_quantize = True
        converter.optimizations = [tf.lite.Optimize.DEFAULT]
        converter.inference_input_type = input_type
        converter.inference_output_type = output_type
        converter.representative_dataset = lambda: representative_dataset_gen(input_shape, samples_dir)

    tflite_model = converter.convert()

    with open(dest, 'wb') as f:
        f.write(tflite_model)
    print(f"Model converted and saved to: {dest}")

def get_neutron_sdk_path():
    """
    Automatically detect the Neutron SDK path from the installed package.
    """
    try:
        # Get the package installation directory
        package_path = os.path.dirname(nconverter.__file__)
        package_path = os.path.dirname(package_path)
        print(f"Found eIQ Neutron SDK at: {package_path}")
        return package_path
    except ImportError:
        print("\nERROR: eiq_neutron_sdk package not found!")
        print("Please install it using pip:")
        print("pip install eiq-neutron-sdk")
        sys.exit(1)

def neutron_converter(origin, output, target='imx95'):
    with open(origin, 'rb') as f:
        model_bytes = f.read()

    cctx = nconverter.CompilationContext()
    cctx.targetOpts = nconverter.getNeutronTarget(target)
    cctx.compilationOpts = nconverter.CompilationOptions()
    converted_model = nconverter.convertModel(list(model_bytes), cctx)

    with open(output, 'wb') as f:
        f.write(bytes(converted_model))

if __name__ == '__main__':

    neutron_sdk_path = get_neutron_sdk_path()

    # Verify the SDK path exists
    if not os.path.exists(neutron_sdk_path):
        print(f"\nERROR: Neutron SDK path does not exist: {neutron_sdk_path}")
        sys.exit(1)

    # Verify required tools exist
    required_tools = ['bin/tflite-profiler', 'bin/tflite-quantizer', 'bin/tflite-optimizer', 'scripts/serialize_image.py']
    for tool in required_tools:
        tool_path = os.path.join(neutron_sdk_path, tool)
        if not os.path.exists(tool_path):
            print(f"\nERROR: Required tool not found: {tool_path}")
            print("Please verify your Neutron SDK installation is complete.")
            sys.exit(1)

    ### DeepLab V3 ####

    # Download model from archive
    url_model = 'http://download.tensorflow.org/models/deeplabv3_mnv2_dm05_pascal_trainaug_2018_10_01.tar.gz'
    packages = [{'url'  : url_model, 'dest' : tmp_dir},]
    fetcher(packages)

    # Convert TF -> TFLite (quantized)
    pb_model_float = os.path.join(tmp_dir, 'deeplabv3_mnv2_dm05_pascal_trainaug','frozen_inference_graph.pb')
    deeplabv3_tflite_quant = os.path.join(models_dir, 'deeplabv3_mnv2_dm05_pascal_quant_uint8_float32.tflite')
    convert_frozen_graph_to_tflite(
        origin=pb_model_float,
        dest=deeplabv3_tflite_quant,
        input_name='MobilenetV2/MobilenetV2/input',
        output_name='ResizeBilinear_2',
        input_shape=[1, 513, 513, 3],
        quantize=True,
        input_type=tf.uint8,
        output_type=tf.float32,
        samples_dir=samples_dir)

    print(f"DeepLab V3 model is saved here: {deeplabv3_tflite_quant}")

    #### YOLOv8n ####

    print("Exporting YOLOv8n model to TFLite with int8 quantization...")
    yolo_cmd = ["yolo", "export", "model=yolov8n.pt", "imgsz=640", "format=tflite", "quantize=8"]
    subprocess.run(yolo_cmd, cwd=tmp_dir, check=True)

    # Copy generated full integer model to models folder
    tmp_model_dir = os.path.join(tmp_dir, 'yolov8n_saved_model/yolov8n_full_integer_quant.tflite')
    yolov8n_tflite_quant = os.path.join(models_dir, 'yolov8n_full_integer_quant.tflite')
    shutil.move(tmp_model_dir, yolov8n_tflite_quant)

    print(f"YOLOv8n model is saved here: {yolov8n_tflite_quant}")

    # Convert TFLite (quantized) -> TFLite (Neutron NPU)
    output_file = os.path.join(models_dir, 'yolov8n_full_integer_quant_neutron.tflite')
    neutron_converter(yolov8n_tflite_quant, output_file)

    #### MiDaS V2 ####

    # Download model from archive
    url_model = 'https://www.kaggle.com/api/v1/models/intel/midas/tfLite/v2-1-small-lite/1/download/1.tflite'
    packages = [{'url' :url_model, 'dest': tmp_dir},]
    fetcher(packages)

    # Resize images to model input size
    resized_images_dir = os.path.join(tmp_dir, 'resized_images')
    resized_paths = resize_images_to_folder(samples_dir, resized_images_dir, target_size=(256, 256))

    # Augment images to generate more samples for quantization
    augmented_images_dir = os.path.join(tmp_dir, 'augmented_images')
    augmented_paths = augment_images(resized_paths, augmented_images_dir, augmentations_per_image=25)

    # Serialize augmented images to binary format (needed by tflite-profiler tool)
    binary_augmented_path = os.path.join(tmp_dir, 'binary_augmented_images')
    Path(binary_augmented_path).mkdir(parents=True, exist_ok=True)

    print(f"Serializing images from {augmented_images_dir} to {binary_augmented_path}")

    serialize_script = os.path.join(neutron_sdk_path, 'scripts', 'serialize_image.py')
    serialize_cmd = [
        'python3', serialize_script,
        '-input-path', augmented_images_dir,
        '-output-path', binary_augmented_path,
        '-output-channel-order', 'RGB',
        '-output-layout', 'NHWC',
        '-output-type', 'float32',
        '-output-mode', '0to1'
    ]
    subprocess.run(serialize_cmd, check=True)

    print(f"Generating a model profile for quantization")

    midas_input_model = os.path.join(tmp_dir, '1.tflite')
    midas_profile_csv = os.path.join(tmp_dir, 'midasv2_profile.csv')
    profile_cmd = [
        os.path.join(neutron_sdk_path, 'bin', 'tflite-profiler'),
        '--input', midas_input_model,
        '--dataset', binary_augmented_path,
        '--output', midas_profile_csv
    ]
    subprocess.run(profile_cmd, check=True)

    # Quantize the model
    midas_quantized = os.path.join(tmp_dir, 'midas_2_1_small_int8_quant.tflite')
    quantize_cmd = [
        os.path.join(neutron_sdk_path, 'bin', 'tflite-quantizer'),
        '--input', midas_input_model,
        '--profile', midas_profile_csv,
        '--output', midas_quantized
    ]
    subprocess.run(quantize_cmd, check=True)

    # Optimize: Convert input type to UINT8
    optimizer_path = os.path.join(neutron_sdk_path, 'bin', 'tflite-optimizer')
    midas_optimized_input = os.path.join(tmp_dir, 'midas_2_1_small_int8_quant_optimized.tflite')
    print(f"Converting input type to UINT8")
    optimize_input_cmd = [
        optimizer_path,
        '--input', midas_quantized,
        '--run=ConvertInputType',
        '--convert-input-type-new-offset=0',
        '--convert-input-type-new-type=UINT8'
    ]
    subprocess.run(optimize_input_cmd, check=True)

    # Optimize: Convert output type to FLOAT32
    midas_final_output = os.path.join(models_dir, 'midas_2_1_small_quant_uint8_float32.tflite')
    print(f"Converting output type to FLOAT32")
    optimize_output_cmd = [
        optimizer_path,
        '--input', midas_optimized_input,
        '--run=ConvertOutputType',
        '--convert-output-type-new-offset=0',
        '--convert-output-type-new-scale=0',
        '--convert-output-type-new-type=FLOAT32',
        '--output', midas_final_output
    ]
    subprocess.run(optimize_output_cmd, check=True)

    print(f"MiDaS V2 model is saved here: {midas_final_output}")