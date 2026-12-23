# Night Light for RepriseOS

Night Light lowers the iPod Classic backlight below the stock minimum, from
Apple's floor of level 6 down to level 1, with optional extra dimming on top.
It can run all the time or between set hours, fading in and out over 10 minutes.

It needs RepriseOS with extension API 2.12 or newer on a 6th or 7th-gen
iPod Classic running Apple firmware 2.0.5.

![Night Light settings](screenshots/settings.png)

## Install

Download `night-light.rvx` from the
[latest release](https://github.com/SenPalpaMemes/night-light/releases/latest),
copy it to `/Reprise/Extensions/` on the iPod, reboot, and turn it on in
Settings > Extensions. It is also listed in the RepriseOS extension catalog.

## Settings

Settings > Night Light, after Brightness:

| Setting | Values |
|---|---|
| Night Light | Off, On, Scheduled |
| Backlight | Stock, then level 5 down to 1 (stock minimum is 6) |
| Extra Dimming | Off, 10 % to 70 %, scaling the picture through the gamma tables |
| From / Until | the hours of the schedule; the window may cross midnight |

Don't run it alongside Night Shift: both own the display gamma tables.

## How it works

OSOS 2.0.5's brightness setter (`0x08363e78`) clamps every level to
`[6, ceiling]` before it writes register `0x28` of the PMU, which accepts 1 to 63.
`hw.c` writes that register with Apple's own `pmu_write` (`0x08363f58`) inside
the same locks Apple takes, never above Apple's ceiling. Before any PMU access
it checks 11 instruction words and literals at those addresses, so other
firmware leaves the backlight untouched. Apple's cached level is left alone, so
the stock setter does not undo the hold; a one-second check re-applies it if
anything does, and turning Night Light off writes Apple's level back.

## Build

```sh
git clone --filter=blob:none --sparse https://github.com/RepriseOS/repriseos
git -C repriseos sparse-checkout set rvx-sdk
git -C repriseos checkout 52ebc1c6ee92d486da581d764d6498ed0f57aa2d
make SDK=$PWD/repriseos/rvx-sdk CROSS_COMPILE=arm-none-eabi-
make check SDK=$PWD/repriseos/rvx-sdk
```

The package is `build/night-light.rvx`. To release, raise `version` in
`manifest.toml`, then run the Build workflow from the Actions tab (or push a
matching `vX.Y.Z` tag): it builds, tests and publishes the GitHub Release with
`night-light.rvx` attached, which the RepriseOS catalog picks up.
`assets/render.py` redraws the Settings icon (`--check` compares).

## License

GPL-3.0-only, see [COPYING](COPYING).
