# AUDIT-home — голосовая часть колонки (домашний ПК)

Дата: 2026-12-16. Машина: домашний ПК (Windows 11, RTX 4060 Ti 8 ГБ). Задача T-0032.
Ревизия: ничего не обучалось, staging на доме не удалялся, чекпойнты не двигались, на VM — только чтение.

## Разделы

1. Что лежит на домашнем ПК (`D:\cp77voice`, `D:\rvc`)
2. Что ушло на VM по MANIFEST и что не ушло
3. Итог A/B по голосу одной таблицей и что решено рабочим
4. Чего по голосу НЕТ: слово активации, RVC-индекс, скрипты под сервер
5. Ответы на 4 вопроса (а–г)
6. Что из этого следует для SPEC и этапов
7. Артефакты и пути

---

## 1. Что лежит на домашнем ПК

### `D:\cp77voice` — 157 368 файлов, 67,09 ГБ

| что | путь | факт |
|---|---|---|
| рабочая модель piper e199 (v2, эпоха 199) | `out2/ru_RU-johnny-medium.onnx` | 63 516 051 Б, sha256 `c5b802f2318bc35f2c3ce2d2c0085c50ca7fb755979288781d64834bfa110a08`, ONNX opset 15, 22 050 Гц моно |
| её конфиг | `out2/ru_RU-johnny-medium.onnx.json` | 5 551 Б, sha256 `68b6015ebd17cdbabd65c163a50935647dcfb2882502a2c36fcde9be334fe353`; espeak `ru`, noise_scale 0.5, noise_w 0.6, length_scale 1.06 |
| модель e209 (архив) | `out2/ru_RU-johnny-medium-e209.onnx` + `.json` | 63 516 051 Б, sha256 `a28ec2f893d5cf1e6378a803ba27ad35c2b480a6e751496fb38e801dba43aff5`; json идентичен e199 |
| модель v1 (архив) | `out/ru_RU-johnny-medium.onnx` + `.json` | 259 эпох, v1; WER/SECS на 20-фразовом тесте не мерились |
| снапшоты и кандидаты | `out/snap_e9…e200.onnx`, `out2/snap_e40…e140.onnx`, `out2/cand_e49…e209.onnx` | 13 файлов в `out/` (508 МБ), 13 в `out2/` (572 МБ) |
| база dmitri | `ckpt/dmitri_medium.ckpt`, `ckpt/dmitri_fixed.ckpt` | 849 329 588 и 849 309 185 Б |
| чекпойнты v1 | `train_runs/lightning_logs/version_7/checkpoints/` | 11 файлов, 9,30 ГБ (эпохи 79…259 + `last.ckpt`); лучший val_mos — `epoch=179-val_mos=2.3585.ckpt` |
| чекпойнты v2 | `train_runs2/lightning_logs/version_0/checkpoints/` | 11 файлов, 9,30 ГБ (эпохи 49…229 + `last.ckpt`); лучший val_mos — `epoch=209-val_mos=2.5610.ckpt`; финальный ONNX собран с `epoch=199-val_mos=2.5251.ckpt` |
| датасет | `dataset/wav/` | 2358 файлов, 418 092 498 Б, WAV 22 050 Гц моно PCM16; сумма 9476,4 с = **157,94 мин** (min 1,0 / med 3,35 / mean 4,02 / max 19,28 с) |
| метаданные | `dataset/metadata.csv`, `stats.json`, `clip_scores.json` | 2358 строк / 2358 записей / оценки SNR и пр. |
| сырьё | `wem/`, `wav48/`, `text/` | 2624 .wem (282 МБ), 2599 wav 48 кГц (2,75 ГБ), 82 МБ текстов локализации |
| код | `staging/voice/scripts/` (31 файл), то же в корне | `build_dataset.py`, `pipeline.py`, `stress_dict.py`, `johnny_tts.py`, `canned_reply.py`, `canned_build_pilot.py`, `measure.py`, `eval_model.py`, `finalize_v2.py`, `testset.csv`, `correct_words*.txt` и др. |
| отчёты | `staging/voice/reports/` (18 файлов), `diag/reports/` (JSON метрик), `diag/journal.md`, `REPORT.md`, `score.json` | метрики piper/silero/fish151/ds100/stress7, `fish_vs_piper.md`, `VOICE-JOURNAL.md` |
| canned-база | `canned/` (35 файлов, 4,1 МБ) | пилот `music_on` (7 вариантов) + `not_recognized` (2) + `action_failed` (1): 10 принятых wav, `manifest.json`, `docs/` |
| staging | `staging/voice/` | 2423 файла, 2 238 251 200 Б (2,24 ГБ) = 2421 из `SHA256SUMS.txt` + `MANIFEST.md` + `SHA256SUMS.txt` |

### `D:\rvc` — 45 219 файлов, 10,35 ГБ (RVC WebUI + окружение)

| что | путь | факт |
|---|---|---|
| репозиторий | `D:\rvc` | RVC-Project/Retrieval-based-Voice-Conversion-WebUI, ветка main, коммит `81eed5e` (2026-08-04) |
| окружение | `.venv` | Python 3.11.18, 9,39 ГБ; torch 2.7.1+cu118, onnxruntime-gpu 1.18.1 и колёса из `requirments_cu118_py312.txt` |
| веса RVC | `assets/weights/G_2333333.pth` | 438 183 907 Б, sha256 `6e1945592a4c66a0923c1359e9138635426e8d7f8cf691b494d1e946f98c78d2` — оригинал, не изменялся |
| инференс-копия | `assets/weights/G_2333333_v2infer.pth` | 146 031 163 Б, sha256 `2ed7134190e571eb558bd41ce4b3e0d905ac84f94781ae320353799db11d73f`; чекпойнт v2 (f0=1, 40 кГц, emb_g 109), упакован `convert_ckpt.py` из тренировочного формата |
| вспомогательные веса | `assets/hubert_base/`, `assets/rmvpe/rmvpe.pt`, `assets/pymss_weights/` | hubert 189 206 711 Б, rmvpe 181 184 272 Б |
| индекс | — | **отсутствует**: каталога `assets/indices` нет, `*.index` на доме и VM не найдено; инференс шёл с `--index-rate 0` |
| `D:\rvc_ref` | 3 файла, 14 530 Б | `config.json`, `infer_cli.py`, `silero_probe.py` (support-файлы, как на VM в `models/rvc/support/`) |

## 2. Что ушло на VM (по MANIFEST) и что нет

Цель на VM: `/home/hermes/telo/voice/`; сейчас **2471 файл, 2,6 ГБ**; свободно на `/` — 29 ГБ.

**Ушло (T-0015, staging 2,24 ГБ, 2421 файл + MANIFEST + SHA256SUMS):**
- `models/` — e199 `ru_RU-johnny-medium.onnx` + json, `v1/` (v1 onnx + json);
- `checkpoints/` — `v1/epoch=179-val_mos=2.3585.ckpt`, `v2/epoch=209-val_mos=2.5610.ckpt` (2 файла, 1,6 ГБ);
- `datasets/` — `metadata.csv`, `stats.json`, `clip_scores.json`, `wav/` (2358 файлов);
- `scripts/` — 31 файл; `reports/` — 18 файлов; `configs/` — 5 файлов (`v1/v2` train config + hparams, `venv_requirements_freeze.txt`);
- `ab/` — T-0016 добавил `e199/` (20 wav) и `e209/` (20 wav);
- добавлено T-0016: `models/ru_RU-johnny-medium-e209.onnx` + json, `reports/T-0016.md`; `SHA256SUMS.txt` дополнен до 2465 строк.

**Проверка 16.12 (только чтение):** `sha256sum -c SHA256SUMS.txt` → **2464 OK, 1 not found** — `ab/_check_e209.wav` (техническая проверка экспорта, удалён намеренно 16.12, строка в списке оставлена; так записано в MANIFEST на VM).

**Лежит на VM, но не из T-0015 MANIFEST:** `models/rvc/G_2333333.pth` (438 183 907 Б, sha256 `6e194559…`) + `models/rvc/support/{config.json,infer_cli.py,silero_probe.py}` — RVC-чекпойнт появился на VM 15.12; в staging на доме он не входил.

**Не ушло (осталось только на доме):** все промежуточные чекпойнты `train_runs/` (9,3 ГБ) и `train_runs2/` (9,3 ГБ); `wav48/` 2,75 ГБ; `wem/` 282 МБ; `cache/` 2,4 ГБ; снапшоты `out/` + `out2/` 1,08 ГБ; `models/fw-large-v3` и `fw-small` 3,4 ГБ; `diag/engines/` 14 ГБ (fish-speech 1.5.1, CosyVoice, venv, колёса); `venv/` 5,2 ГБ; `tools/` 294 МБ; `text/` 82 МБ; `samples/` 38 МБ; wav из `canned/` (в staging только скрипты canned).

## 3. Итог A/B по голосу (один протокол, `diag/testset.csv`, 20 фраз)

Протокол: WER — faster-whisper **large-v3** (cuda, fp16, beam 5, ru, без VAD); SECS — **ECAPA-VoxCeleb** (speechbrain), косинус к облаку `models/ref_emb.pt`; RTF = время синтеза / длительность; piper — ONNX Runtime на CPU; Silero+RVC — GPU cuda:0 fp16 (RTX 4060 Ti).

| ветка / прогон | WER ↓ | SECS ↑ | RTF ↓ | примечание |
|---|---:|---:|---:|---|
| piper e199, повтор 1 | 0.179 | 0.561 | 0.032 CPU (first 0.044 с) | v2, эпоха 199 |
| piper e199, повтор 2 | 0.125 | 0.559 | 0.031 CPU (first 0.043 с) | разброс повторов ΔWER 0,054 |
| piper e209 | 0.163 | 0.553 | 0.032 CPU (first 0.045 с) | эпоха 209; разница к e199 внутри разброса |
| piper v2, старый прогон | 0.175 | 0.568 | 0.026 CPU | `piper_johnny.json`, первый замер |
| Silero ru (aidar, вход RVC) | 0.051 | 0.131 | 0.106 CPU | справочно |
| Silero + RVC, прогон 1 | 0.081 | 0.212 | 0.360 GPU (инференс) | `t0017_rvc_r1.json` |
| Silero + RVC, прогон 2 | 0.087 | 0.209 | 0.345 GPU / 0.809 CPU | цепочка текст→wav 1,18 с/фраза (GPU), сумма 23,69 с на 61,47 с аудио |
| fish-speech 1.5.1 | 0.062 | 0.398 | 2.18 GPU | `fish151.json`; CPU 10,44 |
| CosyVoice3 0.5B | — | — | — | **не поднят**: flow-декодер падает (kernel size 4 при входе 3), русский синтез не идёт |

Справочно, канонический `tests/phrases-ru.txt` (T-0001, другой 20-фразовый набор): piper e199 WER 0.101 / SECS 0.538 / RTF 0.025 CPU; fish 1.5.1 WER 0.080 / SECS 0.387 / RTF 2.22 GPU (10.44 CPU). Порядок тот же.

**Решено рабочим:**
- **piper e199** (`out2/ru_RU-johnny-medium.onnx`, CPU, RTF ~0.03) — единственная рабочая модель голоса;
- e209 — в архив (разница с e199 в пределах разброса повторов);
- fish-speech 1.5.1 — не берём (RTF 2.18 GPU / 10.44 CPU, WER лучше, но медленно);
- CosyVoice3 — не берём (не поднят);
- Silero+RVC — не берём по итогу T-0017 (WER лучше, но SECS 0.21 против 0.55–0.56 и RTF GPU 0.35–0.36).

## 4. Чего по голосу НЕТ

### Своё слово активации
- **Модели, обучения, датасета, бэкенда нет.** Поиск по именам (`*wake*`, `*openwake*`, `*micro*`) на доме и на VM дал 0 профильных файлов; в T-0015 MANIFEST — «не обучена, файлов и кода нет».
- Фраза не выбрана: в `projects/esp32-xiaozhi.md` — «Эй Джонни» или другое (открытый вопрос).
- В проекте железо: ESP32-S3 N16R8, два микрофона ICS-43434 на одной линии; отдельного AFE/бэкенда активации не настроено.

### RVC-индекс
- **Отсутствует:** `D:\rvc\assets\indices` не существует, `*.index` на доме и VM не найдено.
- RVC-инференс работал с `--index-rate 0` (в выводе CLI «Индекс: Не используется») — T-0017.
- `train/train_index.py` в репозитории есть, но фичи не извлекались и индекс не строился. Модель (по T-0017) обучена на 2113 из 2452 сегментов, 338 сегментов без F0.
- Что с ним: для рабочей ветки (piper) он не нужен; строить имеет смысл только если возвращаться к RVC, а она по метрикам T-0017 проигрывает.

### Скрипты под сервер
- **Сервиса/провайдера TTS с Джонни на VM нет.** В `~/tts-models/` только `ru_RU-dmitri-medium`, `ru_RU-irina-medium`, `ru_RU-ruslan-medium` — модели Джонни там нет, бот её сейчас не использует.
- `~/kolonka/kolonka_brain.py` — прототип «мозга колонки» (FastAPI `/health`, `/stt`, `/chat`, `/tts`, `/turn`), но `TTS_MODEL = ~/tts-models/ru_RU-irina-medium.onnx` и персона «Гермес»; Джонни не подключён. Отдельного systemd-юнита TTS нет (только `hermes-gateway`).
- Текстовый слой (`pipeline.py`, `stress_dict.py`, `johnny_tts.py`) и canned (`canned_reply.py` + 10 wav) лежат в `/home/hermes/telo/voice/scripts` и на доме, но на сервере не подключены.
- Формат не сведён: сервер отдаёт устройству **Opus 24 000 Гц моно кадр 60 мс**, piper — **WAV PCM16 22 050 Гц**; ресемпла 22 050→24 000, Opus-кодирования и кадрирования 60 мс нет (зафиксировано в `diag/journal.md`, этап 4).
- Стриминга по предложениям на сервере нет (есть только `johnny_tts.py` с паузами 0.14–0.26 с).

## 5. Ответы на 4 вопроса

**(а) Чем сейчас синтезировать голос Джонни на VM одной командой?**

```bash
echo 'Город сожрал твою мечту. Забери её обратно.' | \
  ~/tts-venv/bin/piper -m ~/telo/voice/models/ru_RU-johnny-medium.onnx \
    -c ~/telo/voice/models/ru_RU-johnny-medium.onnx.json -f johnny.wav
```
Проверено: piper 1.8, RC=0, **2,9 с wall** на одну фразу (включая загрузку модели; вывод проверял в `/dev/null`); 22 050 Гц; конфиг noise_scale 0.5 / noise_w 0.6 / length_scale 1.06. Для e209 — та же команда с `ru_RU-johnny-medium-e209.onnx`.

**(б) Что нужно для вейк-ворда и сколько времени?**

Сейчас не готово ничего (0 файлов). Нужно: 1) выбрать фразу (решение владельца); 2) собрать датасет — записи фразы несколькими голосами (5–10 дикторов × ≥100 повторов), плюс TTS-генерация и негативы (речь/шум/музыка; корпус 158 мин годится как негативы) — ≈2–4 ч; 3) обучить модель на домашней GPU (microWakeWord или openWakeWord, 16 кГц) — ≈3–6 ч; 4) экспорт/квантование (TFLite micro) и вшивание в ассеты платы `telo-s3` + конфиг прошивки — ≈4–8 ч; 5) проверка FAR/FRR на плате (железа нет — пока только офлайн). **Оценка: ≈2–3 рабочих дня (16–24 ч), из них GPU-обучение 3–6 ч.** Ни разу не выполнялось — это оценка, не факт.

**(в) Что реально даёт RVC поверх piper — брать или нет?**

Замеренная ветка — **Silero+RVC**, не piper+RVC (RVC поверх piper не мерили). Она даёт лучший WER (0.081–0.087 против 0.125–0.179 у piper), но тембр Джонни рушится (SECS 0.209–0.212 против 0.553–0.561), скорость хуже на порядок (GPU RTF 0.345–0.360 / CPU 0.809 против 0.031–0.032) и нужна GPU; индекс не строился. **Не брать**, ветку закрыть, `G_2333333.pth` оставить в архиве.

**(г) Что делать с 158 мин датасета дальше?**

Остановить обучение и заморозить корпус как эталон: 2358 реплик, 157,94 мин. Потолок показан: e209 против e199 — в пределах разброса повторов (ΔWER 0.016–0.054, ΔSECS 0.008); эксперимент «100 самых чистых» (WER 0.112 лучше, SECS 0.547 хуже — не выросли все три метрики) отменил 6–8 ч дообучения. Дальше: (1) хранить на доме и VM как регресс-корпус и источник `ref_emb`; (2) использовать как негативы для вейк-ворда; (3) GPU на переобучение той же выборки не тратить; (4) если улучшать голос — только на новом источнике записей (в `wem/` 2624 файла против 2358 использованных — 266 не разобраны, проверить можно, ожидание небольшое).

## 6. Что это значит для SPEC и этапов

- **Этап «TTS-провайдер на VM с Джонни»:** взять piper e199 из `/home/hermes/telo/voice/models`, подключить в сервер (сейчас в `~/tts-models` его нет), добавить Opus 24 кГц моно / кадр 60 мс и ресемпл 22 050→24 000.
- **Этап «Текстовый слой»:** `pipeline.py` (нормализация, транслит, числа, сегментация) + `stress_dict.py` (ударения; «Нетвотч» исключён владельцем) + `johnny_tts.py` (паузы 0.14–0.26 с) + canned-пилот (10 реплик).
- **Этап «Слово активации»:** см. (б), после выбора фразы и получения железа.
- **Не включать в этапы:** e209-модель (архив), fish-speech, CosyVoice3, Silero+RVC, RVC-индекс, дообучение на 158 мин.

## 7. Артефакты

- Дом: `D:\cp77voice\out2\ru_RU-johnny-medium.onnx(.json)`, `out2\ru_RU-johnny-medium-e209.onnx(.json)`, `dataset\`, `train_runs*\`, `ckpt\`, `staging\voice\` (`MANIFEST.md`, `SHA256SUMS.txt`), `canned\`, `diag\`; `D:\rvc\assets\weights\G_2333333.pth`, `G_2333333_v2infer.pth`; `D:\rvc_ref\`.
- VM: `/home/hermes/telo/voice/` (`models/`, `checkpoints/`, `datasets/`, `scripts/`, `reports/`, `configs/`, `ab/`, `MANIFEST.md`, `SHA256SUMS.txt`), `/home/hermes/tts-venv/bin/piper`, `/home/hermes/tts-models/`, `/home/hermes/kolonka/kolonka_brain.py`.
- Отчёты-источники: `reports/T-0001.md`, `reports/T-0015.md`, `reports/T-0016.md`, `reports/T-0017.md`; `projects/esp32-xiaozhi.md`; `DECISIONS.md` (строки 2026-12-15).
