#ifndef WAH_CURSE_H
#define WAH_CURSE_H

struct wah_game;

void curse_add_thirst(struct wah_game *g, int delta);
void curse_add_rage(struct wah_game *g, int delta);
int curse_check_death_company(struct wah_game *g);
void curse_tick(struct wah_game *g);
void curse_after_combat(struct wah_game *g, int intensity);
int curse_mission_finished(struct wah_game *g);

#endif /* WAH_CURSE_H */
