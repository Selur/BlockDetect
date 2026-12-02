##### 2.0.0:
    VapourSynth interface (API 4) in the same plugin file: blockdetect.BlockDetect.
    New parameters offsets, mode and flat; with offsets=true per direction the ratio, period, offset and contrast of
    the best grid (blockiness_<plane>_<h|v>, block_period_..., block_offset_..., block_contrast_...).
    mode=1: steps in flat areas.
    SSE2, AVX2 and AVX-512 give exactly the values of the C code (the 1.x vertical SIMD pass summed only every 8th
    column and read past the row end); the values of opt=0 are unchanged.
    NEON for ARM64 (opt=4, chosen by opt=-1 there), also bit-identical to the C code.
    period_max smaller than period_min is an error.
    Meson build, AviSynth+ C++ interface (3.7.3 or later); wheels for VapourSynth.

##### 1.0.1:
    Fixed type of `planes`.

##### 1.0.0:
    Initial release. (port of ffmpeg blockdetect 72106d6)
