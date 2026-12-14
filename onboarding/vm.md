# Онбординг машины vm

Памятка для агента на VM: он живёт без файлов и без оболочки.

## Как читать репозиторий

Только по HTTPS, анонимно, без авторизации. Ссылки двух видов:

- человекочитаемая: `https://github.com/dobdead-cloud/hermes-fleet/blob/main/TASKS.md`
- машинная (raw, отдаёт чистый текст): `https://raw.githubusercontent.com/dobdead-cloud/hermes-fleet/main/TASKS.md`

Raw-ссылки на всё, что нужно:

- `raw.githubusercontent.com/dobdead-cloud/hermes-fleet/main/FLEET.md`
- `raw.githubusercontent.com/dobdead-cloud/hermes-fleet/main/TASKS.md`
- `raw.githubusercontent.com/dobdead-cloud/hermes-fleet/main/DECISIONS.md`
- отчёт: `raw.githubusercontent.com/dobdead-cloud/hermes-fleet/main/reports/T-XXXX.md`

Проверка, что репозиторий действительно публичный:

```bash
curl -sS -o /dev/null -w '%{http_code}\n' https://raw.githubusercontent.com/dobdead-cloud/hermes-fleet/main/TASKS.md
```

`200` — публичный. Любой другой код — репозиторий закрыт, читать нечем, сказать владельцу.

## Что писать в задачах

- номер `T-XXXX`, пометку `agent: vm|laptop|home`, статус;
- что сделать и критерий приёмки — до начала работы;
- ограничения (что нельзя трогать, какие версии, чего не запускать);
- дедлайн или `—`.

## Чего в задачах не писать

- никаких ключей, токенов, паролей, cookie;
- никаких адресов и логинов: ни IP, ни SSH-хостов, ни портов, ни имён пользователей;
- никаких внутренних путей, по которым можно восстановить доступ;
- ничего, что владелец не хотел бы видеть в публичном репозитории.

Секреты живут только в `~/.hermes/.env` на конкретной машине. В задачах вместо них — «из `.env`, ключ `X`».

## Ревью

У VM нет рук: ревью приходит владельцу текстом в чат. В репозиторий оно попадает только руками — владелец или laptop вставляет строку в `DECISIONS.md`:

```
дата | решение | почему | кто
```

Вид делать, что ревью уже в репозитории, нельзя: если строки нет в `DECISIONS.md`, ревью не внесено.
