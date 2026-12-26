#pragma once

// The main volume of the default sound card, through mixer(3). In C because
// the types of <mixer.h> do not work in C++.

#ifdef __cplusplus
extern "C" {
#endif

// The level is in percent, of the louder side. All return 0 without a mixer.
int mixerRead(int *level, int *muted);
// Moves both sides, to keep the balance.
int mixerMove(int percent);
int mixerToggleMute(void);

#ifdef __cplusplus
}
#endif
