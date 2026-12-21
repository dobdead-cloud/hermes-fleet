# INVENTORY

Что где живёт в парке. Проверено на машинах командами, не по памяти и не со слов.

Правила:
- Секретов здесь нет и не будет: только **имена** переменных и пути, никаких значений.
- Ни адресов, ни логинов, ни ключей — по правилам FLEET.md.
- «Не проверено» — честная пометка, а не пробел. Факт, которого здесь нет, для парка не существует (см. FLEET.md, правило 1).

Дата: 2026-12-14. Машинные шаги на VM выполняет ноут-агент под ключом парка (юзер `hermes`, sudo без пароля). Факты, снятые владельцем вручную, помечены «подтверждено владельцем, командой не перепроверялось». Значения из `.env` не читаются никогда — только имена переменных.

---

## vm — сервер в ДЦ (Debian 12)

Одна машина, две независимые установки Hermes. У каждого агента своя память, свои ключи, свой `HERMES_HOME`.

Источник машинных фактов — ноут-агент под ключом парка; то, что снимал владелец вручную, помечено отдельно и командой не перепроверялось.

- **Юзеры, дома:**
  - `hermes` (uid 1000, `/home/hermes`, `700`) — Johnny (мой Telegram-бот) и точка входа на машину. У него `sudo` без пароля **ограничен списком команд** (ufw, sshd -T, tailscale, journalctl, kill, status/restart отдельных юнитов; проверять `sudo -n -l`, `sudo -n true` пароль требует); полный sudo — по паролю. Дословное правило из `/etc/sudoers.d/` в репозиторий не выкладывается;
  - `valentina` (uid 1001, `/home/valentina`, `700`) — второй бот; в группе `valentina` только, `sudo` **требует пароль** (прав нет);
  - чужие homes закрыты: `head /home/hermes/.hermes/.env` от `valentina` → `Permission denied`, `exit=1`; `touch /etc/…` от `valentina` → `exit=1`; `.env` у обоих `600` (по отчёту владельца).
- **Сервисы (systemd, system):**

  | unit | что | порт | автозапуск |
  |---|---|---|---|
  | `sing-box.service` | egress-прокси (Telegram и HTTP(S) из сети ДЦ) | `127.0.0.1:1080` (mixed SOCKS+HTTP) | enabled, running |
  | `whisper-server.service` | whisper.cpp small, STT для обоих ботов | `127.0.0.1:8090` | enabled, running |
  | `fail2ban.service` | защита SSH | — | enabled |
  | `ssh.service` | sshd, вход по ключу (см. блок `sshd -T` ниже) | `22` | enabled |
  | `caddy.service` | TLS-прокси Hermes Webapp (Caddy 2.6.2, LE на 185-73-215-33.sslip.io) | 80/443 → 127.0.0.1:9120 | enabled, running |

  `ufw`: снаружи открыты 22, 80, 443 (80/443 — Caddy для Hermes Webapp). Локального Telegram Bot API сервера нет (8081/8082 не слушаются) → потолок загрузки у ботов 20 МБ.

  Фактическое состояние sshd (`sudo sshd -T`, снято с VM 14 дек):

  ```
  permitrootlogin without-password
  pubkeyauthentication yes
  passwordauthentication no
  kbdinteractiveauthentication no
  ```

  То есть по паролю не пускает вообще — только ключи; root только по ключу. В `sshd_config` ничего не менялось.

- **Hermes Webapp и Hermes Mobile (2026-12-17):** `webapp.enabled=true`, `host=127.0.0.1`, `port=9120`, `public_url=https://185-73-215-33.sslip.io`; TLS — Caddy 2.6.2 (Let's Encrypt, sslip.io) → `127.0.0.1:9120`; вход — Nous Portal OAuth (`hermes auth status nous` → logged in; клиент в `~/.hermes/webapp/sign-in-registration.json`); `hermes webapp --status` → Serving at http://127.0.0.1:9120; `/api/status` → `auth_required: true`, `auth_providers: ["nous"]`, `auth_flows: ["cookie","native_pkce"]`; плагин `hermes-mobile-app-connector` 2.0.3 enabled; телефон владельца подключён, push-тест OK. Tailscale на VM установлен 2026-12-17 (tailscale 1.106.6, `vm-hermes`, 100.88.214.66, `--accept-dns=false`); SSH VM→home по ключу проверен; телефон в tailnet не вводится (Android — один VPN, конфликт с Hiddify).

- **swap:** `/swapfile` 2 ГБ, в fstab (2026-12-17; без swap сборка Webapp падала: node OOM).

- **Очередь задач:** GitHub Issues в hermes-fleet; воркеры-поллеры — `fleet-worker-home` (дом) и `fleet-worker-laptop` (ноут), cron каждые 5 мин.

- **TTS (2026-12-17):** `tts.provider=johnny`; `tts.providers.johnny` — type command: `/home/hermes/bin/tts-johnny {input_path} {output_path}` (piper из `/home/hermes/tts-venv/bin/piper`, модель `models/ru_RU-johnny-medium.onnx` (e199) → ffmpeg OGG/Opus 48k mono 40k), `voice_compatible: true`, `output_format: ogg`; проверка `text_to_speech_tool` → success (19,46 КБ, 3,76 с). Штатные голосовые ответы в TG — команда `/voice on` (voice_only). Ветка Silero+RVC (T-0042) отклонена владельцем, файлы лежат в `/home/hermes/telo/voice/ab/tg-ab/rvc/` как архив.

- **Боты и профили:**

  | | Johnny | Valentina |
  |---|---|---|
  | юзер / дом | `hermes` / `/home/hermes` | `valentina` / `/home/valentina` |
  | `HERMES_HOME` | `/home/hermes/.hermes` | `/home/valentina/.hermes` |
  | профиль | `default` | `default` |
  | назначение | мой бот-инженер, персона Джонни Сильверхенда | личный бот девушки владельца, домен — туристические КП |
  | юнит | `hermes-gateway.service` (user, `hermes`) | `hermes-gateway.service` (user, `valentina`) |
  | `XDG_RUNTIME_DIR` | `/run/user/1000` | `/run/user/1001` |
  | автозапуск | `enabled` + linger | `enabled` + linger |
  | состояние | `active running` | `active running` с 12:32 14 дек, `NRestarts=1`, `MainPID` стабилен |
  | версия | Hermes v0.23.6, установка git | Hermes v0.23.6, установка git |
  | интерпретатор | управляемый тулчейн, не venv | управляемый тулчейн: `/home/valentina/.hermes/tools/python-3.14.9+20261021-linux-x64/bin/python3` (симлинк на `python3.14`) |
  | токен | переменная `TELEGRAM_BOT_TOKEN` в `/home/hermes/.hermes/.env` | одноимённая в `/home/valentina/.hermes/.env`, **значение своё** (сравнил хеши — разные) |
  | прочее в `.env` | `TELEGRAM_ALLOWED_USERS`, `TELEGRAM_HOME_CHANNEL`, `TELEGRAM_HOME_CHANNEL_THREAD_ID`, `TELEGRAM_PROXY`, `GITHUB_TOKEN` (с 2026-12-17 — рабочий токен владельца, проверено: `api.github.com/user` и issues репозитория → 200; значение не читалось) | `TELEGRAM_ALLOWED_USERS`, `TELEGRAM_PROXY` |
  | тулсеты Telegram | `web, vision, image_gen, tts, skills, todo, memory, session_search, clarify, terminal, file` — с 2026-12-17 (T-0037); плагин `mobile_device` виден включённым; `code_execution`, `browser` и пр. выключены | `web, vision, image_gen, tts, skills, todo, memory, session_search, clarify, file` — `terminal` и `code_execution` выключены |
  | модель / провайдер | `deepseek-v4.1-flash` / `opencode-go` | `deepseek-v4.1-flash` / `opencode-go` |
  | STT | `whispercpp`, `ru` | `whispercpp` через `/home/valentina/bin/stt.sh`, `ru` |
  | картинки | `image_gen.provider = pollinations` | `image_gen.provider = pollinations` |
  | плагинный тулсет | — | `mobile_device` включён для Telegram |
  | персона | `SOUL.md` | `SOUL.md` (667 байт) |

  Память (`memories/`, `skills/`, `state.db`) у каждого своя и между юзерами не видна.

- **Песочница Valentina (drop-in, не правка юнита):**
  `/home/valentina/.config/systemd/user/hermes-gateway.service.d/sandbox.conf`
  ```ini
  [Service]
  ProtectSystem=strict
  ProtectHome=read-only
  ReadWritePaths=/srv/valentina/workspace /home/valentina/.hermes
  PrivateTmp=yes
  NoNewPrivileges=yes
  ```
  По отчёту владельца все пять ключей действуют на живом юните (подтверждено владельцем, командой не перепроверялось). Рядом лежит резервная копия исходного юнита `hermes-gateway.service.bak-20261214`. У Johnny песочницы нет.

- **Таймеры:**

  | юзер | таймер | когда | что делает |
  |---|---|---|---|
  | `hermes` | `hermes-backup.timer` | 03:32 | архив профиля в Telegram владельца |
  | `hermes` | `pylibs-check.timer` | 04:10 | возвращает docx/openpyxl/pypdf/pandas после `hermes update` |
  | `hermes` | `vm-monitor.timer` | каждые 10 мин | мониторинг VM |
  | `hermes` | `vm-digest.timer` | 09:00 | утренняя сводка |
  | `hermes` | `vpn-refresh.timer` | ~04:20 и ~13:20 | обновление подписки sing-box |
  | `valentina` | `hermes-backup.timer` | 03:40 | архив уходит в её чат, локально 7 копий |

  Cron-задач внутри Hermes (`hermes cron list`) ни у одного нет — расписания в systemd-таймерах.

- **Пути:**
  - `/home/hermes/.hermes` — «мозг» Johnny: `config.yaml`, `.env`, `state.db`, `logs/` (`gateway.log`, `agent.log`, `errors.log`), `cache/`, `plugins/`, `skills/`;
  - `/home/hermes/whisper.cpp`, `/home/hermes/tts-venv`, `/home/hermes/tts-models`, `/home/hermes/kolonka`, `/home/hermes/bin`, `/home/hermes/backups`, `/home/hermes/tmp-deliver`;
  - `/home/valentina/.hermes` — то же для неё: `config.yaml`, `.env`, `SOUL.md`, `memories/`, `skills/`, `state.db`, `logs/`, `plugins/`, `tools/` (управляемый python, node, npm);
  - `/home/valentina/.hermes/hermes-agent` — установка Hermes (git);
  - кэш входящих документов: `/home/valentina/.hermes/cache/documents` (непустой, `native-inputs` от 7 дек — документы она уже принимала);
  - `/home/valentina/bin/stt.sh` — обёртка над whisper-server;
  - **workspace бота:** `/srv/valentina/workspace` — `valentina:valentina`, `750`; `/srv` и `/srv/valentina` — `root:root 755`;
  - бэкапы: `/home/hermes/backups`, `/home/valentina/backups`;
  - диск: 60 ГБ, занято 14 ГБ, свободно 43 ГБ.

- **Скиллы Valentina:**
  - `travel/`: `hotel-shortlist-research`, `travel-trip-quotation`;
  - `productivity/`: `microsoft-office`, `pdf`, `document-to-action-items`, `google-workspace`, `maps`, `meeting-action-items`, `product-price-monitor`, `teams-meeting-pipeline`, `weekly-review-planning`;
  - остальные категории — стандартный набор Hermes;
  - библиотеки в управляемом python: `python-docx 1.2.0`, `openpyxl 3.1.5`, `import docx, openpyxl` → ok.

- **Закрытый дефект (14 дек, по отчёту владельца):** её юнит был в петле автоперезапусков с 3 дек — **88 880** рестартов, цикл ~10,7 с. Причина: осиротевший `hermes gateway run` держал хост-гейтвей, systemd-старт получал «already serves profile default» и выходил с кодом 75 при `RestartForceExitStatus=75`. Лечение: `hermes gateway stop` (снял сироту) + штатный старт юнита. Результат: `active running`, `NRestarts=1`, за 3 минуты после старта — 0 записей `Scheduled restart job`, Telegram подключился (polling, поколение 2).

- **Не проверено из репозитория — подтверждено владельцем, командой не перепроверялось:**
  - состояние песочницы: drop-in `sandbox.conf` на месте, и `ProtectSystem`, `ProtectHome`, `ReadWritePaths`, `PrivateTmp`, `NoNewPrivileges` действуют на живом юните;
  - права каталогов: `/home/hermes` `700`, `/home/valentina` `700`, `.env` `600`, `/srv/valentina/workspace` — `valentina:valentina 750`;
  - версии на машине: Hermes v0.23.6 (установка git) у обоих ботов, Python 3.14.9 из управляемого тулчейна;
  - библиотеки в её python: `python-docx 1.2.0`, `openpyxl 3.1.5`, импорт проходит;
  - тулсеты в её `config.yaml`: десять, включая `file`, без `terminal` и `code_execution`;
  - состояние юнита: `active running` после снятия петли, `NRestarts=1`;
  - состав скиллов: `travel/` — `hotel-shortlist-research`, `travel-trip-quotation`; `productivity/` — `microsoft-office`, `pdf`.

- **Не проверено вообще (и не будет):**
  - значения в `.env` обоих ботов — только имена переменных, значения не читались;
  - как именно возникла сирота 3 дек — журнала за тот день нет;
  - фактический лимит входящего файла: своего ключа в конфиге нет, локального Bot API сервера нет → предполагаю 20 МБ, на практике не измерялось;
  - живой тест файлом из Telegram (`.docx`/`.xlsx`) не проводился — это следующий шаг (T-0004);
  - `TELEGRAM_HOME_CHANNEL` у Johnny — на какой чат указывает, не смотрел.

---

## laptop — ноутбук владельца (Windows 11, build 26300)

Проверено командами 2026-12-17 (T-0034). Локальное имя пользователя Windows и пути с ним в репозиторий не выкладываются.

- **Hermes:** v0.23.4 (git `8fc037444731`), Python 3.14.9, профиль `default`. Гейтвей — задача планировщика Windows `Hermes_Gateway` (автозапуск при входе, задержка 30 с, шаблон Hermes v1.4: `RestartOnFailure` PT1M ×999, `ExecutionTimeLimit` PT0S; launcher `Hermes_Gateway.cmd` из `%LOCALAPPDATA%\hermes\gateway-service`, запуск через `wscript.exe //B //Nologo …\.vbs`), `hermes gateway status` — задача зарегистрирована, процесс жив. Задача поставлена XML из шаблона Hermes (`schtasks /create /xml`) под обычным пользователем, UAC не требовался; запись в папке «Автозагрузка», которую сделал `hermes gateway install` при отказе UAC, удалена — автозапуск один. Питание от сети: сон, гибернация и отключение диска — 0 (`powercfg -change -standby|hibernate|disk-timeout-ac 0`); от батареи не менялось.
- **Cron Hermes:** скилл `fleet-worker`, задача `fleet-worker-laptop` (id `aea023134725`, каждые 5 мин, deliver/failure-deliver `local`, catch-up on). Поллинг issues `dobdead-cloud/hermes-fleet`: свои зависшие `agent:laptop`+`status:doing` старше 2 ч → `todo`; взять открытую `agent:laptop`+`status:todo` (SMOKE первой, иначе старейшая по дате) → снять `todo`, повесить `doing`, комментарий `взял <UTC ISO> · worker:laptop` → исполнение отдельной сессией `hermes chat --query-file … --oneshot -Q --in <папка проекта>` → отчёт 5 пунктов → `status:review` (или конечная метка из issue). `approvals.cron_mode` и `single_query_mode` — `deny`; `hermes -z` не используется. Живость cron проверена временной задачей `tmp-heartbeat` (2 запуска за ~4 мин, задача и файл удалены).
- **Проекты:** локальная карта `%USERPROFILE%\projects\workers.md` — `default` → `%USERPROFILE%\projects\hermes-fleet`, `wahagotchi` → `%USERPROFILE%\projects\wahagotchi`, `esp32-xiaozhi` → `%USERPROFILE%\projects\speaker`. Исходники `wahagotchi` и `speaker` на ноуте есть (папки не пустые).
- **Сеть:** Tailscale 1.106.6, имя `laptop`, IP `100.96.187.69`, аккаунт владельца — тот же tailnet, что home; `tailscale status` видит `home` (`100.92.168.110`, online) и телефон владельца (offline). Порты наружу не открывались.
- **GitHub:** gh 2.106.1, вход выполнен (аккаунт владельца, keyring, scopes `repo`, `workflow`, `read:org`, `gist`); метки репо видны (10 шт.: agent:home|laptop|vm, status:todo|doing|review|changes|done, project:esp32-xiaozhi, project:default).
- **SSH:** ноут → VM по ключу работает (exit 0), в части ssh к VM ничего не менялось; sshd на ноуте не поднимался.
- **Не проверено:** реальная перезагрузка Windows с автозапуском задачи (проверены регистрация задачи и `hermes gateway status`); действие закрытия крышки — `powercfg /q` схему `LIDACTION` у Acer не отдаёт, не менялось.

---

## home — домашний ПК владельца (Windows 11, RTX 4060 Ti 8 ГБ)

Проверено командами 2026-12-16 (T-0033). Локальное имя пользователя и пути с ним в репозиторий не выкладываются.

- **Hermes:** v0.23.4 (git `8fc037444731`), Python 3.14.9, профиль `default`; гейтвей — задача планировщика Windows `Hermes_Gateway` (автозапуск при входе, `%LOCALAPPDATA%\hermes\gateway-service\Hermes_Gateway.cmd`), `hermes gateway status` — задача зарегистрирована, процесс жив. Сон при питании от сети отключён (`standby/hibernate/disk-timeout-ac 0`).
- **Cron Hermes:** скилл `fleet-worker`, задача `fleet-worker-home` (id `970371ff4941`, каждые 5 мин, deliver/failure-deliver `local`, catch-up on) поллит issues `dobdead-cloud/hermes-fleet`: `agent:home`+`status:todo` → `doing` → исполнение в отдельной сессии `hermes chat --query-file … --oneshot -Q --in <папка проекта>` → отчёт 5 пунктов + `review` (или метка из issue). `approvals.cron_mode` и `single_query_mode` — `deny`. Логи: `%LOCALAPPDATA%\hermes\logs\`, `hermes cron runs`.
- **Проекты:** локальная карта `%USERPROFILE%\projects\workers.md` — `esp32-xiaozhi`, `wahagotchi`, `default`. `wahagotchi` → `%USERPROFILE%\projects\wahagotchi` — с 2026-12-17 (T-0044) полная копия зеркала из репы `projects/wahagotchi/` (282 файла, 5,2 МБ, включая `.gitignore` и `TZ_V3.md`; `core/`, `main/`, `tools/`, `assets/`, `visual/`, `SPEC.md`, `STATE.md`, `DECISIONS.md`, `run_wahagotchi.cmd`), собран ПК-эмулятор; `esp32-xiaozhi` — исходников на доме пока нет.
- **Сеть:** Tailscale 1.106.4, имя `home`, IP `100.92.168.110`; VM подключена к tailnet (vm-hermes 100.88.214.66, 2026-12-17). Hiddify VPN после настройки запущен, Tailscale `Running`.
- **SSH:** дом → VM по ключу работает (`hermes@…` exit 0); на доме поднят OpenSSH Server 9.5.6.5 — слушает только `100.92.168.110:22`, только ключи, firewall только `100.64.0.0/10`; в `authorized_keys` пользователя — публичный ключ VM (`/home/hermes/.ssh/id_ed25519.pub`, сгенерирован на VM 2026-12-16). С VM обратный вход не проверен: VM не в tailnet.
- **GitHub:** gh 2.106.1, вход выполнен (аккаунт владельца, scope `repo`), git credential настроен; метки `agent:home|laptop|vm`, `status:todo|doing|review|changes|done` созданы (8 шт.).
- **Сборка ПК-эмулятора «Вахагочи» (T-0044, 2026-12-17):** тулчейн LLVM-MinGW 20261202 (clang 23.1.7, ucrt, x86_64) — `llvm-mingw-20261202-ucrt-x86_64.zip` (sha256 `89853cee…`), распакован в `%USERPROFILE%\toolchains\llvm-mingw-20261202-ucrt-x86_64\bin`; SDL2 2.32.10 — `SDL2-devel-2.32.10-mingw.zip` (sha256 `f15cff5f…`), распакован в `build/sdl2/SDL2-2.32.10/x86_64-w64-mingw32` проекта; сборка: `PATH="$HOME/toolchains/llvm-mingw-20261202-ucrt-x86_64/bin:$PATH" bash tools/emu/build_emu.sh` → `build/wahagotchi_emu.exe` (801 280 Б) + `build/SDL2.dll` (1 785 344 Б); `--selftest` PASS (fails=0, frames=1434, screenshots=33), `--benchmark 3` 30.00 FPS.
