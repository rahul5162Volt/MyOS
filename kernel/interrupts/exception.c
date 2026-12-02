#include "exception.h"
#include "exception_vectors.h"

const char* exception_name(unsigned char vector)
{
    switch (vector)
    {
        case EXCEPTION_DIVIDE_ERROR:
            return "Divide Error";

        case EXCEPTION_DEBUG:
            return "Debug";

        case EXCEPTION_NMI:
            return "Non-Maskable Interrupt";

        case EXCEPTION_BREAKPOINT:
            return "Breakpoint";

        case EXCEPTION_OVERFLOW:
            return "Overflow";

        case EXCEPTION_BOUND_RANGE:
            return "Bound Range Exceeded";

        case EXCEPTION_INVALID_OPCODE:
            return "Invalid Opcode";

        case EXCEPTION_DEVICE_NOT_AVAILABLE:
            return "Device Not Available";

        case EXCEPTION_DOUBLE_FAULT:
            return "Double Fault";

        case EXCEPTION_COPROCESSOR_SEGMENT:
            return "Coprocessor Segment Overrun";

        case EXCEPTION_INVALID_TSS:
            return "Invalid TSS";

        case EXCEPTION_SEGMENT_NOT_PRESENT:
            return "Segment Not Present";

        case EXCEPTION_STACK_SEGMENT:
            return "Stack-Segment Fault";

        case EXCEPTION_GENERAL_PROTECTION:
            return "General Protection Fault";

        case EXCEPTION_PAGE_FAULT:
            return "Page Fault";

        case EXCEPTION_RESERVED_15:
            return "Reserved";

        case EXCEPTION_X87:
            return "x87 Floating-Point Exception";

        case EXCEPTION_ALIGNMENT_CHECK:
            return "Alignment Check";

        case EXCEPTION_MACHINE_CHECK:
            return "Machine Check";

        case EXCEPTION_SIMD:
            return "SIMD Floating-Point Exception";

        case EXCEPTION_VIRTUALIZATION:
            return "Virtualization Exception";

        case EXCEPTION_CONTROL_PROTECTION:
            return "Control Protection Exception";

        case EXCEPTION_RESERVED_22:
            return "Reserved";

        case EXCEPTION_RESERVED_23:
            return "Reserved";

        case EXCEPTION_RESERVED_24:
            return "Reserved";

        case EXCEPTION_RESERVED_25:
            return "Reserved";

        case EXCEPTION_RESERVED_26:
            return "Reserved";

        case EXCEPTION_RESERVED_27:
            return "Reserved";

        case EXCEPTION_HYPERVISOR:
            return "Hypervisor Injection Exception";

        case EXCEPTION_VMM_COMMUNICATION:
            return "VMM Communication Exception";

        case EXCEPTION_SECURITY:
            return "Security Exception";

        case EXCEPTION_RESERVED_31:
            return "Reserved";

        default:
            return "Unknown Exception";
    }
}
