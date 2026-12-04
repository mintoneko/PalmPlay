#!/usr/bin/env bash
# Acquire the pinned MediaPipe assets for local tests or a Windows package.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p ui/vendor/wasm
bundle=https://cdn.jsdelivr.net/npm/@mediapipe/tasks-vision@0.10.32
curl --fail --location "$bundle/vision_bundle.mjs" --output ui/vendor/vision_bundle.mjs
for file in vision_wasm_internal.js vision_wasm_internal.wasm vision_wasm_nosimd_internal.js vision_wasm_nosimd_internal.wasm; do
  curl --fail --location "$bundle/wasm/$file" --output "ui/vendor/wasm/$file"
done
curl --fail --location https://storage.googleapis.com/mediapipe-models/hand_landmarker/hand_landmarker/float16/1/hand_landmarker.task --output ui/vendor/hand_landmarker.task
curl --fail --location https://raw.githubusercontent.com/google-ai-edge/mediapipe/v0.10.32/LICENSE --output ui/vendor/LICENSE.txt
