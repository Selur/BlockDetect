# BlockDetect — blockiness measure for AviSynth+ and VapourSynth

BlockDetect measures how blocky a frame is and writes the result into frame properties: the ratio of the gradient at
the block grid to the gradient everywhere else, per plane. With `offsets=true` it also finds where the grid lies:
period (block size), offset (shift of the grid, e.g. after cropping) and how clearly that grid stands out. The
pixels are passed through unchanged.

Based on Remco Muijs and Ihor Kirenko: "A no-reference blocking artifact measure for adaptive video processing", 2005
13th European Signal Processing Conference
([paper](http://www.eurasip.org/Proceedings/Eusipco/Eusipco2005/defevent/papers/cr1042.pdf)), via
[the FFmpeg filter blockdetect](https://ffmpeg.org/ffmpeg-filters.html#blockdetect-1) and Asd-g's AviSynth+ port.
One plugin binary serves both AviSynth+ and VapourSynth on Windows, Linux and macOS.

## Formats

| Host | Formats |
|---|---|
| AviSynth+ (3.7.3+) | planar Y, YUV(A), RGB(A): 8, 10, 12, 14, 16 bit, 32 bit float |
| VapourSynth (API 4, R55+) | Gray, YUV, RGB: 8-16 bit, 32 bit float |

Packed formats (YUY2, RGB24/32 in AviSynth+) and 16 bit half float are not supported.

## Installation

The [releases](https://github.com/Selur/BlockDetect/releases) contain, per platform:

- `BlockDetect-<version>-<platform>.zip`: the plugin file (`BlockDetect.dll`, `libBlockDetect.so`,
  `libBlockDetect.dylib`) for AviSynth+ and manual VapourSynth installs; copy it into the plugin folder.
- a wheel for VapourSynth: `pip install vapoursynth_blockdetect-<version>-py3-none-<platform>.whl` installs the plugin
  into `site-packages/vapoursynth/plugins`, where VapourSynth loads it automatically.

Windows x64, Linux x86_64 (glibc 2.28+) and macOS arm64 (11.0+). The Windows build links its runtime statically: no
Visual C++ redistributable is needed.

## Usage

```avs
# AviSynth+
BlockDetect()                                  # blockiness_y, blockiness_u, blockiness_v
BlockDetect(planes=[0], offsets=true)          # luma: also period, offset and contrast of the grid per direction
BlockDetect(planes=[0], offsets=true, mode=1)  # steps in flat areas instead of the FFmpeg measure
```

```python
# VapourSynth
clip = core.blockdetect.BlockDetect(clip)
clip = core.blockdetect.BlockDetect(clip, planes=[0], offsets=True)
p = clip.get_frame(0).props
print(p['blockiness_y'], p['block_period_y_h'], p['block_offset_y_h'], p['block_contrast_y_h'])
```

Log the frames whose `blockiness_y` is greater than 1.8 (AviSynth+):

```avs
WriteFileIf(last, "log.txt", """propGetFloat(BlockDetect(), "blockiness_y") > 1.8""", "current_frame")
```

## Parameters

| Name | Type | Default | Meaning |
|---|---|---|---|
| clip | clip | | planar clip, see Formats |
| period_min | int | 3 | smallest grid period (block size) searched, 2..32 |
| period_max | int | 24 | largest grid period searched, 2..64, not smaller than `period_min` |
| planes | int[] | all | planes to measure |
| opt | int | -1 | instruction set: -1 best, 0 C, 1 SSE2, 2 AVX2, 3 AVX-512, 4 NEON (ARM64); all give identical results |
| offsets | bool | false | true: search every period at every grid offset and report the best grid per direction (see Frame properties); false: the grid starts at the frame edge (offset 0), as in FFmpeg, and only `blockiness_<plane>` is set |
| mode | int | 0 | measure, see below |
| flat | float | 3.0 | `mode=1` only: largest difference between the two samples on each side of a step for the step to count; 8-bit scale, scaled to the bit depth (float: divided by 255) |

Modes:

- `mode=0`: the measure of FFmpeg. The step between two samples divided by the summed steps of its six neighbours
  (three on each side), summed per column (per row for the other direction). Ratio: mean at the grid positions (the
  largest of the position and its two neighbours) over the mean of all other positions.
- `mode=1`: steps in flat areas. The step between two samples where the samples on both sides of it are flat (see
  `flat`), summed per column with its count. Ratio: mean step at the grid positions over the mean step half a period
  inside the blocks. The outermost columns and rows are left out.

## Frame properties

Plane letters: `y`, `u`, `v`, `a`, or `r`, `g`, `b`, `a` for RGB.

| Property | Type | Set | Meaning |
|---|---|---|---|
| `blockiness_<plane>` | float | always | the largest ratio over all periods (and offsets) of both directions; 1.0 means no grid, larger values stronger blocking |
| `blockiness_<plane>_<dir>` | float | `offsets=true` | ratio of the best grid of the direction |
| `block_period_<plane>_<dir>` | int | `offsets=true` | its period; 0 if no period gives a ratio |
| `block_offset_<plane>_<dir>` | int | `offsets=true` | its offset: block edges lie between x and x + 1 where (x + offset) % period == period - 1 |
| `block_contrast_<plane>_<dir>` | float | `offsets=true` | ratio at the best offset over the median ratio of the other offsets of the same period |

`<dir>`: `h` = vertical block edges (searched along the columns), `v` = horizontal block edges (along the rows).

Reading the values:

- A source cropped by c pixels after encoding with 8 pixel blocks shows the offset c % 8.
- A real grid stands out from the other offsets of its period (contrast well above 1); grain and fine texture give
  contrasts near 1.
- An 8 pixel grid usually also scores high at 16 and 24 (a subset of its edges). Grain and texture can reach a high
  ratio at some period in one direction, but rarely the same period in both directions.
- The values depend on the content; compare them within one source rather than across sources.

## Differences from BlockDetect 1.0.1 and FFmpeg

- VapourSynth interface in the same binary; RGB and Gray in VapourSynth.
- New parameters `offsets`, `mode`, `flat` and the direction properties. Without them the results equal 1.0.1 with
  `opt=0` exactly (checked frame by frame on 8-16 bit, float, RGB and Y).
- The SSE2/AVX2/AVX-512 code of 1.0.1 summed only every 8th column in the vertical pass and read past the end of the
  rows, so its default `opt=-1` gave different values than `opt=0`. Every instruction set now gives the values of the
  C code; NEON is new.
- `period_max` smaller than `period_min` is an error (1.0.1 accepted it and returned 0).
- AviSynth+ C++ interface, 3.7.3 or later; no Visual C++ redistributable needed.
- FFmpeg's `blockdetect` never resets its column sums, so its value for a frame includes all previous frames, and it
  divides by at least 1 where the neighbours do not change. BlockDetect measures every frame on its own, like 1.0.1;
  the values therefore differ from FFmpeg's except in the first frame.

## Building

Meson and a C++17 compiler.

```
meson setup build
meson compile -C build
meson test -C build        # SIMD kernels against C
```

Windows: `build.bat` (meson + ninja, clang-cl if found, else MSVC; static runtime). macOS builds
`libBlockDetect.dylib`. A VapourSynth wheel: `pip wheel .` (installs into `site-packages/vapoursynth/plugins`).

Tests: `meson test` (every instruction set of the CPU against C on random data), `test/test_blockdetect.py [plugin]`
(VapourSynth: all formats and instruction sets, offsets of a synthetic grid, invalid arguments).

## License

GNU General Public License v3, see `LICENSE`. The vendored AviSynth+ and VapourSynth headers keep their own licenses
(`include/`).

## Credits

- Measure: Remco Muijs and Ihor Kirenko (2005)
- FFmpeg blockdetect: Thilo Borgmann and the FFmpeg developers
- BlockDetect for AviSynth+ (1.x): Asd-g
