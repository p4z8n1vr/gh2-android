# Compile AMD's FSR 2.2.1 compute passes directly with the NDK. The game
# supplies exposure, motion and log luminance, then uses its RCAS pass.
FetchContent_Declare(fsr2
    URL https://codeload.github.com/GPUOpen-Effects/FidelityFX-FSR2/tar.gz/1680d1edd5c034f88ebbbb793d8b88f8842cf804
    URL_HASH SHA256=19df8378ea882d437a6d61eeaa1c50b7e091fe409dd3029be8f0d819c7a89d75
    SOURCE_SUBDIR src/ffx-fsr2-api/shaders)
FetchContent_MakeAvailable(fsr2)
set(fsr2_dir "${fsr2_SOURCE_DIR}/src/ffx-fsr2-api/shaders")
ghc_shader(fsr2_prepare.comp fsr2_prepare kFsr2Prepare)
# AMD allocates the prepared YCoCg image as RGBA16_FLOAT. Match that
# format in the GLSL declaration to preserve negative chroma channels.
foreach(pass reconstruct_previous_depth depth_clip lock accumulate)
    ghc_shader("${fsr2_dir}/ffx_fsr2_${pass}_pass.glsl" "fsr2_${pass}" "fsr2_${pass}"
        -fshader-stage=compute -O -DFFX_GPU=1 -DFFX_GLSL=1 -DFFX_HALF=0 -Drgba16=rgba16f
        -DFFX_FSR2_OPTION_UPSAMPLE_SAMPLERS_USE_DATA_HALF=0
        -DFFX_FSR2_OPTION_ACCUMULATE_SAMPLERS_USE_DATA_HALF=0
        -DFFX_FSR2_OPTION_REPROJECT_SAMPLERS_USE_DATA_HALF=0
        -DFFX_FSR2_OPTION_POSTPROCESSLOCKSTATUS_SAMPLERS_USE_DATA_HALF=0
        -DFFX_FSR2_OPTION_UPSAMPLE_USE_LANCZOS_TYPE=2
        -DFFX_FSR2_OPTION_REPROJECT_USE_LANCZOS_TYPE=0
        -DFFX_FSR2_OPTION_HDR_COLOR_INPUT=0
        -DFFX_FSR2_OPTION_LOW_RESOLUTION_MOTION_VECTORS=1
        -DFFX_FSR2_OPTION_JITTERED_MOTION_VECTORS=0
        -DFFX_FSR2_OPTION_INVERTED_DEPTH=1
        -DFFX_FSR2_OPTION_APPLY_SHARPENING=1)
endforeach()
