# Wildz: a synth that grows outdoors

![Wildz](docs/screenshots/wildz.png)

An ambient instrument for Akai MPC standalone: four layers of calculated nature and warm synths, blended by dragging the sun (or moon)
over a paper-cut landscape. No samples.

**Status:** version 0.2.0, tested on an MPC Key 61.

## What it does
- 31 nature sources: two winds, leaves, rain (two), storm, far thunder, ocean, creek, lake shore, cave drips, a dawn chorus and eight songbirds,
  owl, dove, loon, gull, crickets, cicadas, bees, frogs, wolves, whale, campfire.
- 16 synth sources: pads, choir, reed, strings, kalimba, harp, marimba, bells, bowl, flute, pan pipe, clarinet, sub, drone, keys.
- **Tuned**: birds, drops, bubbles, wind and animals sing the notes you play.
- **Snow** (pages WILD and MOVE): turn it up and the sky drops snow instead of rain. Weather then says how hard, from flurries to a blizzard.
- **Weather** (calm to storm) and **Time Of Day** (who sings, the light in the picture).
- Macros: Dew (shimmer), Bark (crunch), Breeze (movement, longer tails), Moss (worn and dark).
- 51 programs, three of them in the snow. Outdoors: With Keys, or Always On (quietens when the song stops or on All Notes Off).
- Mod wheel adds weather, aftertouch opens the filter and adds Dew, sustain and pitch bend work.

## Pages
WILD (the sixteen Q-Links you need, and the window with the puck), NATURE (layers A, B), SYNTH (layers C, D), SHAPE (envelopes, filter),
MOVE (LFO, puck, wildlife, key, life and snow), SPACE (reverb, echo, width).

## Not included
Loading your own WAV files; dice keys; MPE.

## Install
Copy the folder `GreasyCratez - VST - Wildz` to a `VST2 Plugins` folder on a drive. Needs MPC OS 3.10.1 or later, with
Preferences > Enhancements (Beta) > Enable Enhancements and External Plugin Support. Instruments do not run on the MPC Sample.

## Measured on the PC
The first 48 programs between -21.4 and -17.9 dB (-18.9 to -15.3 on a low chord), peak 0.72 or less. Tuned calls within 7 cents (median) in the rendered sound. No repeat in 130 s for
any of the 31 nature sources. CPU about 4 % of one PC core in the worst programs. Projects and programs from 0.1.1 sound the same, sample for sample. See tests/probe.cpp. Not measured: CPU and frame rate on an MPC.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Changes

- 0.2.0: Snow, a new knob on WILD and MOVE, off by default. Life moves from WILD to MOVE. Three programs added at the end. Saved projects do not change.
- 0.1.1: factory programs start with Volume 6 dB lower (0 dB or less, not +6). Saved projects do not change.
- 0.1.0: first public release.

## Licence

MIT, Copyright (c) 2026 GreasyCratez. See [LICENSE](LICENSE).
