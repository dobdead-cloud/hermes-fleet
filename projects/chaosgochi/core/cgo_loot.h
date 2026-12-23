/* cgo_loot — добыча (дроп-таблицы), победа над боссом и гарантия реликвий. */
#ifndef CGO_LOOT_H
#define CGO_LOOT_H

#include "cgo_model.h"

/* Чистый выбор по броску 0..99; -1 если сумма drop_pct < 100 и бросок не попал. */
int cgo_loot_choose_roll(int game, uint32_t roll);
/* Один случайный предмет за победу (nullptr-безопасно: возвращает индекс 0..5). */
int cgo_loot_roll(cgo_game *g, int game);
/* Победа над боссом (полная Арена): bosses++, скрытая дельта boss_win, порог 10/20/30. */
void cgo_boss_defeated(cgo_game *g);

#endif /* CGO_LOOT_H */
