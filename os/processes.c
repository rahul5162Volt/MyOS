#include "processes.h"

#include "screen_kit.h"

#include "process/process.h"
#include "sched/thread.h"

#define PROCESSES_ROWS 16
#define PROCESSES_TOP  112

static const char* processes_state_name(thread_state_t state)
{
    switch (state)
    {
        case THREAD_READY:
            return "ready";
        case THREAD_RUNNING:
            return "running";
        case THREAD_SLEEPING:
            return "sleeping";
        case THREAD_BLOCKED:
            return "waiting";
        case THREAD_DEAD:
            return "ended";
        default:
            return "?";
    }
}

static void processes_draw(void)
{
    thread_info_t threads[PROCESSES_ROWS];
    uint32_t count = scheduler_list_threads(threads, PROCESSES_ROWS);
    kit_line_t line;

    for (uint32_t i = 0; i < PROCESSES_ROWS; ++i)
    {
        kit_line_clear(&line);

        if (i < count)
        {
            kit_line_number(&line, threads[i].id);
            kit_line_pad(&line, 6);
            kit_line_text(&line, threads[i].name);
            kit_line_pad(&line, 23);

            if (threads[i].pid == 0)
            {
                kit_line_text(&line, "kernel");
            }
            else
            {
                kit_line_number(&line, threads[i].pid);
            }

            kit_line_pad(&line, 31);
            kit_line_text(&line, processes_state_name(threads[i].state));
            kit_line_pad(&line, 41);
            kit_line_number(&line, (int64_t)threads[i].ticks_run);
        }

        kit_text(32, (uint16_t)(PROCESSES_TOP + 40 + i * 32), 960, line.text, KIT_TEXT,
                 KIT_BACKGROUND, 2);
    }

    kit_line_clear(&line);
    kit_line_number(&line, process_count());
    kit_line_text(&line, " processes, ");
    kit_line_number(&line, scheduler_thread_count());
    kit_line_text(&line, " threads");

    kit_text(32, 672, 960, line.text, KIT_DIM, KIT_BACKGROUND, 2);
}

void processes_run(void)
{
    kit_frame("Processes", "Esc back");

    kit_text(32, PROCESSES_TOP - 24, 960, "ID    Name             Process Status    CPU ticks",
             KIT_DIM, KIT_BACKGROUND, 2);

    processes_draw();

    for (;;)
    {
        unsigned char key = kit_wait_key();

        if (key == KIT_KEY_ESCAPE)
        {
            return;
        }

        if (key == 0)
        {
            kit_draw_uptime();
            processes_draw();
        }
    }
}
