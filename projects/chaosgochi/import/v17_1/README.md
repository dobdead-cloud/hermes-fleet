# import/v17_1 — компактные бинарники V17.1 (локально)

Сохранено из комплекта `Vahagochi_Dev_V17_1.zip` (28,7 МБ, 755 файлов, SHA256
сходятся) — только нужное для сборки ассетов/рендера, без PNG-дублей:

- `background/` — 14 фонов 240×240 (28 832 Б, 4bpp), `01_lair_fx.bin` (LFX1,
  75 532 Б), `07_ritual_fx.bin` (354 223 Б), `seal.bin`, `06_breach/iron.bin`
  (54 648 Б, атлас Дредноута) и `wastes.bin`.
- `layers/` — `figure.bin` 9 форм (21 536 Б) + `08_lord/seal.bin` для Молитвы.
- `audio/` — 14 WAV (12 из V16 + `blaster.wav`, `landing.wav` 22,05 кГц).
- `docs/` — `INVASION.md`, `DUEL.md`, `INTEGRATION.md`, `README_V17.txt`,
  `Vahagochi_TZ_V13.md`, `balance.json` (идентичен V16), `manifest.json`,
  `alignment.json`, эталонные C99-заголовки (`pet.h`, `lair_runtime.h`,
  `duel.h`, `invasion.h`, `invasion_scene.h` и др.).

В репозиторий бинарники не кладутся (только этот README). PNG-исходники V18.1
лежат в `import/v18_1/`; для сборки `assets.bin` (этап 3.5) используются
компактные bin из этого набора + новые PNG Арены/Дредноута из V18.1.
