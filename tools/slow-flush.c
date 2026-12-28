/*
 * A slow disk for QEMU on Linux: preloaded, it holds back the first
 * SLOW_FLUSH_COUNT flushes in all by SLOW_FLUSH_MS, as a busy
 * host can. The guest sees a drive that stays busy. See qemu-test.sh.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <unistd.h>

static unsigned setting(const char* name)
{
    const char* value = getenv(name);

    return value != 0 ? (unsigned)strtoul(value, 0, 10) : 0;
}

int fdatasync(int fd)
{
    static atomic_uint done;
    int (*next)(int) = (int (*)(int))dlsym(RTLD_NEXT, "fdatasync");

    if (atomic_fetch_add(&done, 1) < setting("SLOW_FLUSH_COUNT"))
    {
        usleep(setting("SLOW_FLUSH_MS") * 1000);
    }

    return next(fd);
}
