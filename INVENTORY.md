# INVENTORY

Что где живёт в парке. Проверено на машинах, не по памяти.

Правила:
- Секретов здесь нет и не будет: только **имена** переменных и пути, никаких значений.
- Ни адресов, ни логинов, ни ключей — по правилам FLEET.md.
- «Не проверено» — честная пометка, а не пробел. Факт, которого здесь нет, для парка не существует (см. FLEET.md, правило 1).

Дата последней сверки: 2026-12-14.

---

## laptop — ноутбук владельца (Windows 11, build 26300)

- **Юзер, дом:** `dobde`, `C:\Users\dobde`.
- **Сервисы:** Hermes desktop app, профиль `default`, гейтвей `running`; отдельного systemd/служебного юнита нет — живёт как приложение. `hermes cron list` — задач нет.
- **Боты и профили:** один профиль `default` (я, инженер парка). Модель `deepseek-v4.1-flash` через `opencode-go`. Других профилей нет.
- **Пути:**
  - `HERMES_HOME`: `C:\Users\dobde\AppData\Local\hermes`;
  - клоны: `C:\Users\dobde\projects\hermes-fleet` (эта борда), `C:\Users\dobde\projects\speaker` (проект «Тело»);
  - кэш и временные файлы: `%LOCALAPPDATA%\hermes\cache` (scratch — там же);
  - логи: `%LOCALAPPDATA%\hermes\logs`;
  - доступ к VM: ключ `~/.ssh/hermes_dcvm` (файл, содержимое не здесь). Других ключей для парка нет.
- **Не проверено:**
  - подключён ли Telegram к этому профилю (все Telegram-боты парка живут на VM);
  - версия Hermes на ноутбуке `v0.23.4`, на VM `v0.23.6` — расхождение версий не выравнивалось.

---

## vm — сервер в ДЦ (Debian 12)

Две независимые установки Hermes под разными пользователями. Одна машина = два агента, у каждого своя память, свои ключи, свой дом.

- **Юзеры, дома:**
  - `hermes` (uid 1000, `/home/hermes`, права `700`) — Johnny, он же мой доступ по SSH; `sudo` **без пароля** (`/etc/sudoers.d/90-hermes`);
  - `valentina` (uid 1001, `/home/valentina`, права `700`) — второй бот; в группе `valentina` только, `sudo` требует пароль, т.е. прав нет;
  - `/home/hermes` закрыт от неё (`Permission denied`, проверено), `/home/valentina/.hermes` закрыт от `hermes` без `sudo`; `.env` у обоих `600`.
- **Системные сервисы (автозапуск — systemd, system):**

  | unit | что | порт | активен |
  |---|---|---|---|
  | `sing-box.service` | egress-прокси (Telegram и HTTP(S) из сети ДЦ) | `127.0.0.1:1080` (mixed SOCKS+HTTP) | да |
  | `whisper-server.service` | whisper.cpp small, STT для обоих ботов | `127.0.0.1:8090` | да |
  | `fail2ban.service` | защита SSH | — | да |
  | `ssh.service` | вход по ключу | `22` | да |

  `ufw`: снаружи открыт только 22. Локального Telegram Bot API сервера нет (портов 8081/8082 никто не слушает).

- **Боты и профили:**

  | | Johnny | Valentina |
  |---|---|---|
  | юзер / дом | `hermes` / `/home/hermes` | `valentina` / `/home/valentina` |
  | `HERMES_HOME` | `/home/hermes/.hermes` | `/home/valentina/.hermes` |
  | профиль | `default` | `default` |
  | назначение | мой (инженер) бот, персона Джонни Сильверхенда | личный бот владельца для девушки |
  | юнит | `hermes-gateway.service` (user, `hermes`) | `hermes-gateway.service` (user, `valentina`) |
  | автозапуск | `enabled` + `linger` | `enabled` + `linger` |
  | состояние | `active running` | юнит в цикле рестартов, бота обслуживает осиротевший процесс — см. «Расхождения» |
  | токен | переменная `TELEGRAM_BOT_TOKEN` в `/home/hermes/.hermes/.env` | одноимённая переменная в `/home/valentina/.hermes/.env`, **значение своё** (сравнил хеши — разные) |
  | прочее в `.env` | `TELEGRAM_ALLOWED_USERS`, `TELEGRAM_HOME_CHANNEL`, `TELEGRAM_HOME_CHANNEL_THREAD_ID`, `TELEGRAM_PROXY` | `TELEGRAM_ALLOWED_USERS`, `TELEGRAM_PROXY` |
  | тулсеты Telegram | `web, vision, image_gen, tts, skills, todo, memory, session_search, clarify` — **без `terminal` и `file`** | ровно те же девять |
  | модель / провайдер | `deepseek-v4.1-flash` / `opencode-go` | `deepseek-v4.1-flash` / `opencode-go` |
  | STT | `whispercpp`, язык `ru` | `whispercpp` (wrapper `/home/valentina/bin/stt.sh`), язык `ru` |
  | картинки | `image_gen.provider = pollinations` | `image_gen.provider = pollinations` |
  | персона | `SOUL.md` в `HERMES_HOME` | `SOUL.md` в её `HERMES_HOME` (667 байт, от 3 дек) |

  У каждого свои `memories/`, `skills/`, `cron/`, `state.db` — из моих сессий её память не видна и наоборот.

- **Таймеры:**

  | юзер | таймер | когда | что делает |
  |---|---|---|---|
  | `hermes` | `hermes-backup.timer` | 03:32 | архив профиля в Telegram-чат владельца |
  | `hermes` | `pylibs-check.timer` | 04:10 | возвращает docx/openpyxl/pypdf/pandas после `hermes update` |
  | `hermes` | `vm-monitor.timer` | каждые 10 мин | мониторинг VM |
  | `hermes` | `vm-digest.timer` | 09:00 | утренняя сводка |
  | `hermes` | `vpn-refresh.timer` | ~04:20 и ~13:20 | обновление подписки sing-box |
  | `valentina` | `hermes-backup.timer` | 03:40 | её архив уходит **в её** Telegram-чат, локально 7 копий |

  Cron-задач внутри Hermes (`hermes cron list`) ни у одного нет — расписания живут в systemd-таймерах.

- **Пути:**
  - `/home/hermes/.hermes` — её «мозг» Johnny: `config.yaml`, `.env`, `state.db`, `logs/` (`gateway.log`, `agent.log`, `errors.log`), `cache/`, `plugins/`;
  - `/home/hermes/whisper.cpp`, `/home/hermes/tts-venv`, `/home/hermes/tts-models`, `/home/hermes/kolonka`, `/home/hermes/bin`, `/home/hermes/backups`, `/home/hermes/tmp-deliver`;
  - `/home/valentina/.hermes` — то же для неё: `config.yaml`, `.env`, `SOUL.md`, `memories/`, `skills/`, `state.db`, `logs/`, `plugins/`;
  - кэш входящих документов: `/home/valentina/.hermes/cache/documents` (непустой, `native-inputs` от 7 дек — документы она уже принимала);
  - `/home/valentina/bin/stt.sh` — обёртка над whisper-server;
  - `/home/valentina/backups`, у Johnny `/home/hermes/backups`;
  - `/srv` — пустой каталог `root:root 755`, рабочего каталога для ботов **ещё нет**;
  - диск: 60 ГБ, занято 14 ГБ, свободно 43 ГБ.

- **Расхождения «история vs машина» и известные дефекты:**
  - **Юнит `valentina`/`hermes-gateway` в цикле рестартов:** `NRestarts=88501`, состояние `activating (auto-restart)`. Причина в журнале: `The host gateway already serves profile 'default' — nothing to start`, процесс выходит с кодом 75, а в юните `RestartForceExitStatus=75` — отсюда бесконечный перезапуск и ~8 с CPU каждый круг;
  - **Фактически бота обслуживает осиротевший процесс:** PID 14795, `/home/valentina/.hermes/tools/…/python3 -m hermes_cli.main --profile default gateway run --quiet`, работает с 3 дек, слушает `127.0.0.1:50897`, держит `gateway.lock`/`gateway.pid`/`gateway.sock`. Он не в cgroup юнита;
  - из истории: бот создавался 3 дек, токен вписывался владельцем вручную (`TOKEN_OK`), белый список — её Telegram ID; всё это совпадает с машиной;
  - из истории: `/home/hermes` закрывался `chmod 700` тогда же — на машине действительно `700`.

- **Не проверено:**
  - почему процесс 14795 живёт вне юнита (запускался вручную или юнит «потерял» его при обновлении) — не выяснял;
  - лимит размера входящего файла: своего ключа в `config.yaml` нет, локального Bot API сервера нет → потолок телеграм-бота 20 МБ; на практике не измерял;
  - может ли Valentina читать `.docx`/`.xlsx`: библиотеки (`python-docx`, `openpyxl`) ставились скриптом `ensure-pylibs` для Johnny, для её окружения не проверял;
  - `TELEGRAM_HOME_CHANNEL` у Johnny — на какой чат указывает, не проверял (значение не читал);
  - состояние `vpn-refresh` и содержимое подписки — вне этой задачи.

---

## home — домашний ПК владельца (Windows, RTX 4060 Ti 8 ГБ)

- **Не проверено: всё.** Доступа с ноутбука нет, машина включается по необходимости; Hermes на ней пока не поднимался под парк.
- Известно со слов владельца: GPU-машина для батчей (обучение, рендер), в другой сети, включается вручную.
- Задач `agent: home` в работе нет: T-0001 висит в `todo`.
