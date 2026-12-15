# SCBL Traditional → Simplified Chinese Toolkit

**English** | [简体中文](README.zh-CN.md)

Companion tools for converting the official Traditional Chinese localization of
*Tom Clancy's Splinter Cell: Blacklist* (2013) to Simplified Chinese:
font rebuilding, subtitle editing and video conversion.

> The text conversion uses the `tw2s` profile of
> [OpenCC](https://github.com/BYVoid/OpenCC). It is a **glyph conversion, not a translation**;
> the conversion scripts themselves are not distributed in this repository.

This repository contains scripts, self-made tools and documentation only.
It does **not** include the game, original UMD archives, fonts or video files.

---

## Contents

- [Repository layout](#repository-layout)
- [Requirements](#requirements)
- [Font tooling](#font-tooling)
- [Video conversion](#video-conversion)
- [Text manifest](#text-manifest)
- [Deployment](#deployment)
- [Credits](#credits)
- [License and disclaimer](#license-and-disclaimer)

## Repository layout

```
SCBL/
├─ README.md                 (this file, English)
├─ README.zh-CN.md           (Chinese)
├─ fusionfix/               official release backup + patched build
├─ guard/                   SC6Guard.asi (log / crash dump)
├─ docs/
│  ├─ 文本清单.md             text manifest (.cht + subtitle UMD tables)
│  ├─ 字体度量分析.md         font metrics of the original fonts (Chinese)
│  └─ 视频转换说明.txt         video conversion notes (Chinese)
├─ script/
│  ├─ build_font_gfx.py      Source Han Sans → Scaleform GFx tag 1005
│  ├─ font_metrics_report.py per-glyph metrics of the 9 original fonts
│  ├─ check_font_coverage.py Source Han coverage of original code points
│  ├─ mp4_to_bik.py          MP4 → Bink 1
│  ├─ bik_to_mp4.py          Bink → MP4
│  └─ *.bat                  drag-and-drop launchers
```

## Requirements

- Windows 10/11 64-bit
- Python 3.11 (3.9+ also works)
- `pip install fonttools`
- [RAD Video Tools](https://www.radgametools.com/bnkdown.htm) for video conversion
- [FFmpeg](https://ffmpeg.org/) for video conversion
- Game files + [FusionFix](https://github.com/ThirteenAG/WidescreenFixesPack/releases/tag/scb)

Default tool paths (override with environment variables):

| Tool | Default path | Environment variable |
| --- | --- | --- |
| `radvideo64.exe` | `D:\Software\RADVideo\` | `SCBL_RADVIDEO` |
| `ffmpeg.exe` / `ffprobe.exe` | `D:\Software\Subtitle Edit\ffmpeg\` | `SCBL_FFMPEG` / `SCBL_FFPROBE` |

## Font tooling

The original `fonts_cht.gfx` is a Scaleform GFx `DefineCompactedFont` (tag 1005)
vector font: name `DFPHeiMediumB5`, nominal 256, CJK advance 191,
median glyph box 176×173.

`build_font_gfx.py` rebuilds the Han glyphs from Source Han Sans SC 360 and
normalizes them to the original CJK metrics. Latin letters, digits and symbols
reuse the **original glyph data block byte-for-byte**, so in-block contour
references stay valid.

```powershell
python script\build_font_gfx.py build-mixed `
  --font localization\SourceHanSansSC-VF.ttf `
  --template package\font\fonts_cht.gfx `
  --converted-umd temp\build\loc-cht.umd `
  --extra-text temp\build\dialogue_chars.txt `
  --out temp\build\fonts_cht_sc.gfx --weight 360

python script\build_font_gfx.py verify --gfx temp\build\fonts_cht_sc.gfx
```

- GFx glyph coordinates have **Y pointing down**; `GlobalOffset` is relative to
  the start of the font container (including the `name\0` header).
- New Han glyphs are appended after the original glyph block; the file is about
  0.64 MB larger than a full rebuild.
- Result: 3,800,018 B / 3,489 glyphs, CJK median `xmin/xmax=7/183`,
  `top/bottom=171/2`.
- Weight: the original Han ink height is **1.012× the Latin cap height**, while
  Source Han Sans is natively 1.254×; glyphs are therefore fitted to the median
  ink box (176×173, shifted down ~13 units) and **wght 350–360** matches the
  original stroke thickness (400 is ~10% heavier). Full derivation:
  [`docs/字体度量分析.md`](docs/字体度量分析.md) (Chinese).

Companion tools:

- `font_metrics_report.py`: exports per-glyph metrics (advance / bbox / bearings)
  for the 4,734 code points of the 9 original fonts;
- `check_font_coverage.py`: checks direct Source Han coverage and fallbacks for
  the original code points.

## Video conversion

Game videos are RAD Game Tools **Bink 1** (magic `BIKi`), not MP4/AVI.

```powershell
# MP4 -> Bink 1 (no audio, 120 frames by default)
python script\mp4_to_bik.py SC6_CHS.mp4 --out temp\build\video\SC6_Disclaimer.bik --verify

# Bink -> editable MP4
python script\bik_to_mp4.py SC6_Disclaimer.bik --out SC6_Disclaimer.mp4
```

You can also drop files onto `script\mp4转bik.bat` / `script\bik转mp4.bat`.

Both scripts work around the classic RAD quirks:

- no Unicode paths and no `/` separators → intermediate files go to a pure
  ASCII temp directory;
- the encoder/decoder window never closes by itself → completion is detected by
  "output size + process CPU stable" and the process is then terminated;
- Bink 1 drops the last input frame → one cloned frame is appended with `tpad`
  to keep the original frame count.

## Text manifest

Full tables: [`docs/文本清单.md`](docs/文本清单.md) (Chinese).

| Category | Location | Count |
| --- | --- | ---: |
| UI text | `Localization\Loc_*.cht` inside `loc-cht.umd` | 14 (10 changed) |
| Subtitle entries | `tempconversationcht.xml` / `tempmapcht.xml` inside UMDs | 260 UMDs / 273 entries |
| Loose subtitles | `update\Localization\Subtitles\<UMD>\<entry>.xml` | 260 dirs / 273 files |
| Subtitle lines | `<Local Version="Chinese Traditional" Text>` | 130,917 |

## Deployment

1. Close the game and back up `src\SYSTEM\dinput8.dll`, `src\SYSTEM\scripts`,
   `src\SYSTEM\update` and `data\Videos\cht\SC6_Disclaimer.bik`;
2. Merge the release package's `游戏根目录\src` and `游戏根目录\data` into the
   game root;
3. Set `[Engine.Engine] Language=cht` in `src\SYSTEM\Blacklist.ini`;
4. Launch the game and check menus / HUD / subtitles / disclaimer;
5. Roll back by restoring the backups and setting `Language=int`.

Notes:

- There is a single package, `out\CHS` (loose-subtitle baseline with the patched
  FusionFix and `SC6Guard.asi`). Whole-UMD subtitle archives and the
  `编辑源/Dialogue_Text` copy are no longer shipped: the loose XML is the edit source;
- The Ultimate ASI Loader must be **`dinput8.dll`**; the `version.dll` form does
  not load the ASI and the `update` folder is ignored;
- Do not overwrite the original UMDs (`loc-cht.umd`, `dynamicwin.umd`, `UMDs\*.umd`);
- The video can only be replaced directly at
  `data\Videos\cht\SC6_Disclaimer.bik`; `update` cannot override it.

## Credits

| Project | Purpose | Link |
| --- | --- | --- |
| Fusion Fix (ThirteenAG) | loose-file overrides (`ResolveOverride`), ASI | https://github.com/ThirteenAG/WidescreenFixesPack/releases/tag/scb |
| OpenCC | Traditional → Simplified (`tw2s`) | https://github.com/BYVoid/OpenCC |
| Source Han Sans SC (Adobe) | Simplified Han glyphs | https://github.com/adobe-fonts/source-han-sans |
| Scaleform GFx SDK | tag 1005 font format reference | https://github.com/ramisp2020/Autodesk-Scaleform-GFx-SDK |
| RAD Video Tools | Bink codec | https://www.radgametools.com/bnkdown.htm |
| FFmpeg | video transcoding | https://ffmpeg.org |

## License and disclaimer

- The scripts and documentation in this repository may be used and modified
  freely; third-party components keep their own licenses (FusionFix, OpenCC,
  Source Han Sans OFL, RAD Video Tools, FFmpeg).
- *Tom Clancy's Splinter Cell: Blacklist*, its text, fonts and videos are
  copyright Ubisoft. This repository contains no original game files.
- For personal study and localization research only; do not use commercially.
