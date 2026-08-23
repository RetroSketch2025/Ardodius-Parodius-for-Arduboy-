// sfx.h

#include <ArduboyTones.h>

const uint16_t sfx_coin[] PROGMEM = {
  NOTE_REST, 10,
  NOTE_C6, 60,
  NOTE_REST, 10,
  NOTE_E6, 60,
  TONES_END
};

const uint16_t sfx_ding[] PROGMEM = {
  NOTE_REST, 5,
  NOTE_G5, 80,
  NOTE_REST, 20,
  TONES_END
};

#define SFX_COIN sfx_coin
#define SFX_DI_DING sfx_ding