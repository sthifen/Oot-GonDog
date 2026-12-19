# Zelda: Ocarina of Time without overclocking (sthifen's fork)

Work on top of [arthur-moebios' fork](https://github.com/arthur-moebios/Ounce2NX)
toward 30 fps in handheld mode at the stock clocks (CPU 1020, GPU 461, memory
1331 MHz). One commit is WhiteCoreWebUI's (`gpu_mesh_batch_ind`).

**It is not there yet.** Kokiri Forest and the field take about 59 to 80 ms a
frame (12 to 17 fps) on one Switch 1, with the picture at 427x240.

## What is new

| What | Where |
|---|---|
| Plants that stand still, and grass up to a shorter distance with fewer blades | `tools/shaders/o2n_stillwind.py` |
| Far trees with fewer and larger leaf clusters (`--leaves`) | `tools/shaders/o2n_stillwind.py` |
| A haze over what is far | `tools/shaders/o2n_farfog.py` |
| Vertex shaders that take their light from one probe | `tools/shaders/o2n_vsprobe.py` |
| Pieces under a number of pixels left out of the depth pass | `gpu_hide_pieces` |
| Compute rounds in one frame of n, fog volumes that tint nothing | `gpu_dispatch_every`, `gpu_fog_flat` |
| Small models far away left out; tree and leaf distances of every scene | rows `farhide` and `trees` of the profile |
| Fixes: RomFS image without a `romfs` folder, texture memory given back, ground in stripes in large places, a spill wait that never ended | runtime |

The switches are described in [engine-switches.md](../../docs/engine-switches.md).
The shader tools make a fix pack from your own dump. Packs hold game data:
do not share them.

## Known problems

- Some trees near the camera are missing: only their shadow shows. The same
  trees show from far away. The cause is not known.
- Hiding far models has shown no clear gain in speed so far.
- Red or green flashes at the horizon at times; things come and go far away.
- The D-pad's left and right together show the picture without some of the
  quick paths, to look for what is missing. It is slow, and the last form of it
  has not been tried on a console yet.

## The settings used

These differ from the profile's defaults. Add them to the game's `game.ini` on
the card, in place of the lines with the same names, and choose Object detail:
Lower, Tree and leaf distance: Quarter and Hide far models: On.

```ini
gpu_hide_pieces = 8
gpu_mesh_batch_ind = on
gpu_fog_flat = on
gpu_dispatch_every = 3 eacb0fb5db476ba8 e7798c202c2c1c44 1dfb379ab782b247
gpu_skip_shadow = off
gpu_probe_every = 24
shader_prefetch_mib = 32
gpu_skip = bc9d26e29a45e6b6 e6df2f14035e7be7 4c7d6be5a7717c8d 839241636fce850a 140a2125c2e3c9ce eb021183bf9b0092 65a079a285d693a0
gpu_skip = 3fa631a86435d3e8 a667b8bba94befa2 acf47e2515a2aad1
gpu_skip = 066f5daf12e43c71 3500af98dd8372cb
gpu_skip = 9e6b00b050e30801 6ad776ca0a3d72b4 856424a0069b04f8 bcb82bfa39eaca53
gpu_skip = 292c4efd297bb625 04942f42cae10d0f f4a0f6e622caa08d 04dcc00044aadd02 69c96afef37c6010 d75d590f87752c5c 9896cd1aff8b08b7
gpu_skip = bf25988ae891e3b2 3bd3e635112c4662 43f195a18453d39e 1c2548f4c2ad048a 6a251c855f56acec 188b7d79d5eb9739 a5aec04a23b2a7f7
gpu_skip = d08c7c542edbf077 227aa3be2e910a95 cc1e2a23cd02e6a6 086f4dce2fa04191 0464c8579ec2412c 853ce8dd7e79d4cc 9dc103f230b6cfde
gpu_skip = 17c8ab6419068d4b 101ecb327aafe9b1
gpu_skip = c5cc5f535aeccf1a 50d3050cfa7cded5
gpu_skip = 5088c9ab1ccd796e 966b4377168a10e3 11c3ef2c915b900f f0eb4e83126d8c7c
gpu_skip = f85bb2e8d78b864c ac2f3feb11427426
```
