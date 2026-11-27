#ifndef EARRING_AUDIO_SERVICE_H
#define EARRING_AUDIO_SERVICE_H

#include <stdint.h>
#include <stdbool.h>

/* Audio envelope (F04): PDM -> PCM(16k mono) -> 20-40ms RMS -> 0..100 with
 * adaptive noise floor. No PCM is stored outside record mode (PRD §8/§9). */

int  audio_service_init(void);

/* Pull a fresh envelope level 0..100. Call ~AUDIO_BLOCKS_PER_SEC times/sec.
 * Returns 0 on success, negative if no new block. */
int  audio_service_level(uint8_t *level);

/* True when a sudden loud burst just crossed AUDIO_BURST_TH (bird surprised). */
bool audio_service_burst(void);

/* Start/stop the DMIC stream. */
void audio_service_enable(bool en);

#endif /* EARRING_AUDIO_SERVICE_H */
