#include "screen.h"

/* One program draws at a time: programs run one inside another. */
static uint32_t screen_owner;
/* The program that mapped the screen, if one has. */
static uint32_t screen_holder;
static int screen_damaged;
static int screen_muted;

int screen_claim(uint32_t pid)
{
    if (screen_muted || (screen_holder != 0 && screen_holder != pid))
    {
        return 0;
    }

    screen_owner = pid;

    return 1;
}

int screen_hold(uint32_t pid)
{
    if (screen_holder != 0 && screen_holder != pid)
    {
        return 0;
    }

    screen_holder = pid;
    /* It writes pixels directly, so it counts as drawing from now on. */
    screen_owner = pid;

    return 1;
}

void screen_release(uint32_t pid)
{
    if (screen_holder == pid)
    {
        screen_holder = 0;
    }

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
