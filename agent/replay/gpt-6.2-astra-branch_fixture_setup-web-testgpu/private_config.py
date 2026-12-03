"""Process-local R62 + VA V3 configuration previously measured on this tablet."""
import hashlib
import json
from pathlib import Path

def select(out):
    app = Path('/opt/gpt-6.2-astra-ipad_branch_instrument-wtruby-20261128')
    r62 = Path('/opt/gpt-6-astra-pro-chromewebgpufix/gpt-6.2-astra-astra_driver-r62')
    browser = app/'debian-chromium-156/chromium'
    va = app/'vaapi-producer-sync-4aef5760/v4l2_request_drv_video.so'
    driver = r62/'libvulkan_powervr-gpt-6.2-astra-astra_driver-wtruby-r62.so'
    profile = Path(__file__).with_name('r62-profile.env')
    icd = r62/'icd.json'
    hashes = {profile:'6bf15b2abc749bead3cd90bfa005b26597d4c07e34d98672b6be1a552e898523',
              browser:'89cabc96fdadb9296253039620776f4e934f7817929e076258443cd575f9ccf6',
              va:'d21e8f4670adcb366864f275481193f019933ee5b6f45235cb04a2ff5201f0ff',
              driver:'5357cc0cd039792633422cd4d93e6a0abda891c672a0c3735208d8dd79706ae4'}
    for path,digest in hashes.items():
        with path.open('rb') as stream:
            if hashlib.file_digest(stream,'sha256').hexdigest() != digest:
                raise ValueError(f'Unexpected hash: {path}')
    if (r62/json.loads(icd.read_text())['ICD']['library_path']).resolve() != driver.resolve():
        raise ValueError('Unexpected R62 ICD library selection')
    env = dict(line.split('=',1) for line in profile.read_text().splitlines())
    env.update(PVR_I_WANT_A_BROKEN_VULKAN_DRIVER='1',AURORA_VK_ASTC_SHIM='1',LD_PRELOAD='/opt/aurora-gbm/libgbmnv12.so',
               LIBVA_DRIVER_NAME='v4l2_request',VK_DRIVER_FILES=str(icd),MESA_SHADER_CACHE_DIR=str(out/'mesa-cache'),
               LD_LIBRARY_PATH=str(browser.parent/'private-libs'),LIBVA_DRIVERS_PATH=str(va.parent))
    flags = ['--ignore-gpu-blocklist','--use-vulkan','--use-angle=vulkan','--disable-angle-features=enableMultisampledRenderToTexture',
             '--enable-gpu-rasterization','--force-device-scale-factor=1','--window-size=1280,1100','--window-position=0,90',
             '--hardware-video-device-path=/dev/dri/renderD128','--enable-logging=stderr',
             '--enable-features=Vulkan,AcceleratedVideoDecoder,VulkanFromANGLE,DefaultANGLEVulkan,VaapiIgnoreDriverChecks,ReduceHardwareVideoDecoderBuffers',
             '--disable-features=PreferV4L2VideoAcceleration']
    (out/'private-provenance.json').write_text(json.dumps({str(p):h for p,h in hashes.items()},indent=2))
    return str(browser),flags,env
