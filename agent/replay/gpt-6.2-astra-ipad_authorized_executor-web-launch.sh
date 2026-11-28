#!/usr/bin/env bash
# Process-private replay of the 2026-11-28 physical-iPad configurations.
# Run as tablet inside the existing Xorg :0 session. No system packages change.
set -euo pipefail

mode=${1:-h264}
if (($#)); then shift; fi
gpu_v2=0
async_va=0
while (($#)); do
  case "$1" in
    --gpu-v2) gpu_v2=1 ;;
    --async-va) async_va=1 ;;
    *) printf 'Unknown option: %s\n' "$1" >&2; exit 2 ;;
  esac
  shift
done
case "$mode" in
  h264|h265|measure|aquarium) ;;
  *) printf 'Usage: %s {h264|h265|measure|aquarium} [--gpu-v2] [--async-va]\n' "$0" >&2; exit 2 ;;
esac
if ((gpu_v2)) && [[ "$mode" != aquarium ]]; then
  printf 'The V2 compiler was verified with Aquarium; keep the measured media configuration on R62.\n' >&2
  exit 2
fi
if ((async_va)) && [[ "$mode" == aquarium ]]; then
  printf 'The asynchronous VA comparison applies only to media.\n' >&2
  exit 2
fi
if [[ $(id -un) != tablet ]]; then
  printf 'Run this launcher as tablet in the existing Xorg :0 session.\n' >&2
  exit 2
fi

base=/home/tablet/gpt-6.2-astra-ipad_branch_instrument-wtruby-20261128
stage=/opt/gpt-6.2-astra-ipad_branch_instrument-wtruby-20261128
r62=/opt/gpt-6-astra-pro-chromewebgpufix/gpt-6.2-astra-astra_driver-r62
script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
profile="$base/r62-profile.env"
[[ -r "$script_dir/gpt-6.2-astra-ipad_authorized_executor-r62-profile.env" ]] && profile="$script_dir/gpt-6.2-astra-ipad_authorized_executor-r62-profile.env"
printf '%s  %s\n' 6bf15b2abc749bead3cd90bfa005b26597d4c07e34d98672b6be1a552e898523 "$profile" | sha256sum -c --status
mapfile -t gates < "$profile"
(( ${#gates[@]} == 25 )) || { printf 'Expected exactly 25 selected profile values.\n' >&2; exit 2; }
for gate in "${gates[@]}"; do
  [[ "$gate" =~ ^(G9P_[A-Z0-9_]+|AURORA_VK_ASTC_SHIM_DISABLE)=1$ ]] || { printf 'Unexpected profile entry.\n' >&2; exit 2; }
done

# These changes exist only in this launcher process and its children.
# Presence-based debug variables must be absent, not set to zero.
while IFS= read -r name; do
  case "$name" in
    G9P_*|LIBVA_TRACE*|LIBVA_V4L2_*|V4L2R_*|LIBVA_DRIVERS_PATH|VK_DRIVER_FILES|VK_ICD_FILENAMES|VK_INSTANCE_LAYERS|VK_LAYER_PATH|MESA_SHADER_CACHE_DIR|MESA_SHADER_CACHE_DISABLE|AURORA_VK_ASTC_SHIM|AURORA_VK_ASTC_SHIM_DISABLE|LD_PRELOAD|LD_LIBRARY_PATH)
      unset "$name" ;;
  esac
done < <(compgen -e)

icd="$r62/icd.json"
gpu_dso="$r62/libvulkan_powervr-gpt-6.2-astra-astra_driver-wtruby-r62.so"
gpu_sha=5357cc0cd039792633422cd4d93e6a0abda891c672a0c3735208d8dd79706ae4
if ((gpu_v2)); then
  icd="$stage/fs-route-v2-3a64d88c/icd.json"
  gpu_dso="$stage/fs-route-v2-3a64d88c/libvulkan_powervr-fs-route-v2.so"
  gpu_sha=39a9b5c3335fdf7f7da1b37063c822e19152216f0af28235cd6b9f5dcb5a1783
fi
printf '%s  %s\n' "$gpu_sha" "$gpu_dso" | sha256sum -c --status
python3 - "$icd" "$gpu_dso" <<'PY'
import json, pathlib, sys
manifest = pathlib.Path(sys.argv[1])
selected = pathlib.Path(json.loads(manifest.read_text())["ICD"]["library_path"])
if not selected.is_absolute():
    selected = manifest.parent / selected
if selected.resolve() != pathlib.Path(sys.argv[2]).resolve():
    raise SystemExit("ICD does not select the hash-verified task DSO")
PY

run="$base/review-launches/$(date -u +%Y%m%dT%H%M%SZ)-$$-$mode"
mkdir -p "$run/profile" "$run/mesa-cache"
common=(--ozone-platform=x11 --ignore-gpu-blocklist --use-vulkan
  --use-angle=vulkan --disable-angle-features=enableMultisampledRenderToTexture
  --enable-gpu-rasterization --force-device-scale-factor=1
  "--user-data-dir=$run/profile" --no-first-run --no-default-browser-check
  --remote-debugging-address=127.0.0.1 --remote-debugging-port=9228
  --window-size=1280,1100 --window-position=0,90)
env_args=("${gates[@]}" PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1
  AURORA_VK_ASTC_SHIM=1 LD_PRELOAD=/opt/aurora-gbm/libgbmnv12.so
  DISPLAY=:0 XAUTHORITY=/run/user/1000/Xauthority XDG_RUNTIME_DIR=/run/user/1000
  LIBVA_DRIVER_NAME=v4l2_request "VK_DRIVER_FILES=$icd" "MESA_SHADER_CACHE_DIR=$run/mesa-cache")

if [[ "$mode" == aquarium ]]; then
  browser=/usr/lib/chromium/chromium
  flags=(--enable-features=Vulkan,AcceleratedVideoDecoder)
  url=https://webglsamples.org/aquarium/aquarium.html
else
  app="$stage/debian-chromium-156"
  browser="$app/chromium"
  printf '%s  %s\n' 89cabc96fdadb9296253039620776f4e934f7817929e076258443cd575f9ccf6 "$browser" | sha256sum -c --status
  va="$stage/vaapi-producer-sync-4aef5760"
  va_sha=d21e8f4670adcb366864f275481193f019933ee5b6f45235cb04a2ff5201f0ff
  if ((async_va)); then
    va="$stage/vaapi-dmabuf-6660c2f"
    va_sha=cdee6ce8724231884f3c2400c4a95297e329bdb076276317f9a112464ec89b28
  fi
  printf '%s  %s\n' "$va_sha" "$va/v4l2_request_drv_video.so" | sha256sum -c --status
  env_args+=("LD_LIBRARY_PATH=$app/private-libs" "LIBVA_DRIVERS_PATH=$va")
  flags=(--hardware-video-device-path=/dev/dri/renderD128 --enable-logging=stderr
    --enable-features=Vulkan,AcceleratedVideoDecoder,VulkanFromANGLE,DefaultANGLEVulkan,VaapiIgnoreDriverChecks,ReduceHardwareVideoDecoderBuffers
    --disable-features=PreferV4L2VideoAcceleration)
  if [[ "$mode" == measure ]]; then
    url="file://$base/media/player.html"
  else
    url="file://$base/media/big-buck-bunny-1080p-$mode.mp4"
  fi
fi

printf '%s\n' "${env_args[@]}" > "$run/selected-environment.txt"
printf '%q ' "$browser" "${common[@]}" "${flags[@]}" "$url" > "$run/command.sh"
printf '\n' >> "$run/command.sh"
printf 'Task profile and logs: %s\n' "$run"
printf 'Close this task browser before starting another GPU workload.\n'
if [[ "$mode" == measure ]]; then
  printf 'The measurement page waits for the supplied CDP runner to call measurement.run("h264" or "h265").\n'
fi
exec env "${env_args[@]}" "$browser" "${common[@]}" "${flags[@]}" "$url" > "$run/chromium.log" 2>&1
