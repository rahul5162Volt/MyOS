#include "exception_handler.h"

#include <stdint.h>

#include "cpu.h"
#include "exception.h"
#include "exception_vectors.h"
#include "kprintf.h"
#include "process/process.h"

/*
 * A fault in user mode is the program's own problem: its process ends and
 * the kernel carries on. NMI, double fault and machine check are about
 * the machine, not the program.
 */
static int exception_is_user_fault(const exception_frame_t* frame)
{
    uint32_t vector = arch_frame_vector(frame);

    return arch_frame_from_user(frame) && vector != EXCEPTION_NMI &&
           vector != EXCEPTION_DOUBLE_FAULT && vector != EXCEPTION_MACHINE_CHECK &&
           process_current() != 0;
}

void exception_handler(exception_frame_t* frame)
{
    if (frame == 0)
    {
        kprintf("\n*** exception_handler: null frame\n");
        cpu_stop();
    }

    /* Read it first: a later fault would overwrite it. */
    uintptr_t fault = arch_fault_address();

    uint32_t vector = arch_frame_vector(frame);
    const char* name = exception_name((unsigned char)vector);

    if (exception_is_user_fault(frame))
    {
        kprintf("user fault: pid %u: %s, eip=%08x cr2=%08x: process ended\n",
                (unsigned)process_current()->pid, name, (unsigned)arch_frame_instruction(frame),
                vector == EXCEPTION_PAGE_FAULT ? (unsigned)fault : 0u);

        process_exit(PROCESS_EXIT_FAULT(vector));
    }

    arch_exception_log(frame, name, fault);
    arch_exception_draw(frame, name, fault);
    cpu_stop();
}
