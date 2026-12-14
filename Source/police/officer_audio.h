#ifndef OFFICER_AUDIO_1478_H
#define OFFICER_AUDIO_1478_H
#include "officers.h"
/* Call on the game thread each live officer update. playing is true only in
 * the donor cruise phase (event 7..8). Call stop_all on pause/UI/cutscene/world
 * changes/recall, including branches that skip the normal pose update. */
void ob_audio_update(int index,bool playing,OBVec3 position,float fade);
void ob_audio_stop_all(void);
#endif
