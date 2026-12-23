/* cgo_hidden — скрытые шкалы (благосклонность, скверна, слава, сущность). */
#ifndef CGO_HIDDEN_H
#define CGO_HIDDEN_H

#include "cgo_model.h"

void cgo_hidden_add(cgo_game *g, int favor, int corruption, int glory, int essence);
void cgo_hidden_event(cgo_game *g, int event);   /* CGI_HEV_* */

#endif /* CGO_HIDDEN_H */
