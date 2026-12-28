#include "screen.h"

/* One program draws at a time: programs run one inside another. */
static uint32_t screen_owner;
static int screen_damaged;
static int screen_muted;

int screen_claim(uint32_t pid)
{
    if (screen_muted)
    {
        return 0;
    }

    screen_owner = pid;

    return 1;
}

void screen_release(uint32_t pid)
{
    if (screen_owner == pid)
    {
        screen_owner = 0;
        screen_damaged = 1;
    }
}

int screen_taken(void)
{
    return screen_owner != 0;
}

int screen_take_damage(void)
{
    int damaged = screen_damaged;

    screen_damaged = 0;

    return damaged;
}

void screen_mute(int muted)
{
    screen_muted = muted;
}
