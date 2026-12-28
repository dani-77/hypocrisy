#include "soundcard.h"

// The one of the base system: src/mixer.h has the same name.
#include </usr/include/mixer.h>
#include <stddef.h>

static struct mixer *openMixer(void)
{
    struct mixer *mixer = mixer_open(NULL);
    if (!mixer)
        return NULL;
    // Some cards have no master volume.
    struct mix_dev *device = mixer_get_dev_byname(mixer, "vol");
    if (!device)
        device = mixer_get_dev_byname(mixer, "pcm");
    if (!device) {
        mixer_close(mixer);
        return NULL;
    }
    mixer->dev = device;
    return mixer;
}

static float moved(float side, int percent)
{
    const int level = MIX_VOLDENORM(side) + percent;
    return level <= 0 ? MIX_VOLMIN : level >= 100 ? MIX_VOLMAX : MIX_VOLNORM(level);
}

int mixerRead(int *level, int *muted)
{
    struct mixer *mixer = openMixer();
    if (!mixer)
        return 0;
    const mix_volume_t volume = mixer->dev->vol;
    *level = MIX_VOLDENORM(volume.left > volume.right ? volume.left : volume.right);
    *muted = MIX_ISMUTE(mixer, mixer->dev->devno);
    mixer_close(mixer);
    return 1;
}

int mixerMove(int percent)
{
    struct mixer *mixer = openMixer();
    if (!mixer)
        return 0;
    const mix_volume_t volume = {
        .left = moved(mixer->dev->vol.left, percent),
        .right = moved(mixer->dev->vol.right, percent),
    };
    const int result = mixer_set_vol(mixer, volume);
    mixer_close(mixer);
    return result == 0;
}

int mixerToggleMute(void)
{
    struct mixer *mixer = openMixer();
    if (!mixer)
        return 0;
    const int result = mixer_set_mute(mixer, MIX_TOGGLEMUTE);
    mixer_close(mixer);
    return result == 0;
}
