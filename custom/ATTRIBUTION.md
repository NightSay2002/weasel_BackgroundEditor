# HK Next-Character Data

Vocabulary source: Rime Cantonese contributors,
https://github.com/rime/rime-cantonese/blob/259f0e48bba840c3a2e0d117539e96937f3d89bc/essay-cantonese.txt

Source commit: `259f0e48bba840c3a2e0d117539e96937f3d89bc`

Source SHA-256: `D08836175F598219F43C2F2F9E12E12711212DBEFE08D57B2EDDB7A9D9F22A5D`

License: Creative Commons Attribution 4.0 International (CC BY 4.0).
https://creativecommons.org/licenses/by/4.0/
The upstream license text is included in `licenses/LICENSE-CC-BY`.

Changes on 2026-09-20: OpenCC s2hk normalization; aggregate frequencies of
single-Han-character continuations using preceding contexts of length 1..3;
retain seven candidates per context; add explicit Cantonese ranking boosts
for 我/你/佢 followed by 哋; compile into librime-predict database format.
The ranking boosts are editorial preferences, not measured frequencies.
The derived TSV and database are distributed under CC BY 4.0.

No endorsement by the upstream authors or Apple is implied.

Prediction engine: https://github.com/rime/librime-predict at
`920bd41ebf6f9bf6855d14fbe80212e54e749791`, BSD-3-Clause.
Its original license is included in `licenses/LICENSE-librime-predict`.
`librime-predict.patch` records this project's engine modifications.

## Quick5 default profile

- Quick5 schema and supplementary dictionary from [rime-quick](https://github.com/rime/rime-quick/tree/b398117c9bd6c844a3ba9eda19a5ce97308e7d75).
  See [authors](licenses/AUTHORS-rime-quick) and [LGPL-3.0](licenses/LICENSE-rime-quick).
- Cangjie base table from [rime-cangjie](https://github.com/rime/rime-cangjie/tree/09f8650c378229eeeb720f8e4a00eccb36175382).
  See [authors](licenses/AUTHORS-rime-cangjie), [license](licenses/LICENSE-rime-cangjie)
  and the GPL notice in the dictionary header.
- The additional quick_hk.tsv table derives from the same pinned Cantonese
  vocabulary above (CC BY 4.0). For each pair of adjacent BMP Han characters
  in U+3400..U+9FFF, sum the source frequencies and sort the following
  characters by descending frequency. The Lua filter appends these choices
  after the original ranked predictions, skipping duplicates.
- The release uses [librime 1.13.1](https://github.com/rime/librime/releases/tag/1.13.1)
  with its bundled Lua and prediction plugins. The custom predictor patch
  described above is not applied to that binary.
- The project maintainer supplied and authorized distribution of the cropped
  [default illustration](defaults/quick5-night.png) in this project and README.
  The permission covers this use and does not specify a separate reuse license.
  The full source image is not included.
