"""Generate gamedata/textures/fx/nlc_bleed_noise.dds for the bleeding film (shaders/r3/nlc_bleed.h).

512x512, four independent tiling fbm layers (one per channel), value noise on a periodic lattice with smoothstep
interpolation, 5 octaves (periods 4, 8, 16, 32, 64 per tile), each layer
normalised to mean 0.5 and spread STD. Uncompressed A8R8G8B8 (loads as B8G8R8A8_UNORM),
one mip: the shader samples level 0 only and magnifies.

    python engine/nlc_tools/make_bleed_noise.py
"""

import os
import struct

import numpy as np

SIZE = 512
OCTAVES = 5
BASE_PERIOD = 4
SEED = 20261129
STD = 0.12


def value_noise(rng, period, size):
    lat = rng.random((period, period))
    x = np.arange(size) * period / size
    i0 = np.floor(x).astype(int)
    f = x - i0
    f = f * f * (3.0 - 2.0 * f)
    i1 = (i0 + 1) % period
    i0 = i0 % period
    # rows (y) then columns (x)
    a = lat[np.ix_(i0, i0)]
    b = lat[np.ix_(i0, i1)]
    c = lat[np.ix_(i1, i0)]
    d = lat[np.ix_(i1, i1)]
    fx = f[None, :]
    fy = f[:, None]
    top = a + (b - a) * fx
    bot = c + (d - c) * fx
    return top + (bot - top) * fy


def fbm(rng, size):
    s = np.zeros((size, size))
    amp, total = 0.5, 0.0
    for o in range(OCTAVES):
        s += amp * value_noise(rng, BASE_PERIOD << o, size)
        total += amp
        amp *= 0.5
    return s / total


def write_dds(path, rgba):
    h, w, _ = rgba.shape
    DDSD_CAPS, DDSD_HEIGHT, DDSD_WIDTH, DDSD_PITCH, DDSD_PIXELFORMAT = 0x1, 0x2, 0x4, 0x8, 0x1000
    DDPF_ALPHAPIXELS, DDPF_RGB = 0x1, 0x40
    DDSCAPS_TEXTURE = 0x1000
    flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT
    header = struct.pack("<4sIIIIIII", b"DDS ", 124, flags, h, w, w * 4, 0, 1)
    header += b"\0" * 44  # reserved1
    header += struct.pack("<IIIIIIII", 32, DDPF_RGB | DDPF_ALPHAPIXELS, 0, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
    header += struct.pack("<IIIII", DDSCAPS_TEXTURE, 0, 0, 0, 0)
    assert len(header) == 128
    bgra = rgba[:, :, [2, 1, 0, 3]]
    with open(path, "wb") as fh:
        fh.write(header)
        fh.write(bgra.astype(np.uint8).tobytes())


def main():
    rng = np.random.default_rng(SEED)
    chans = [fbm(rng, SIZE) for _ in range(4)]
    # the 4x4 base lattice makes the contrast of each layer a matter of luck: same mean and spread for all four
    chans = [np.clip(0.5 + (c - c.mean()) * (STD / c.std()), 0.0, 1.0) for c in chans]
    rgba = np.stack([np.clip(np.round(c * 255.0), 0, 255) for c in chans], axis=-1)
    root = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
    out = os.path.join(root, "gamedata", "textures", "fx", "nlc_bleed_noise.dds")
    write_dds(out, rgba)
    for n, c in zip("RGBA", chans):
        print("%s min %.3f max %.3f mean %.3f std %.3f" % (n, c.min(), c.max(), c.mean(), c.std()))
    # tiling check: the wrapped neighbour of the last column/row must be as close as any inner neighbour
    for c in chans:
        assert abs(c[:, -1] - c[:, 0]).max() < 0.05 and abs(c[-1, :] - c[0, :]).max() < 0.05
    print("wrote", out, os.path.getsize(out), "bytes")


if __name__ == "__main__":
    main()
