#ifndef KERNEL_TEST_RESULTS_H
#define KERNEL_TEST_RESULTS_H

typedef struct
{
    int page_allocation;
    int reserved_memory;
    int multiple_page_allocation;
    int multiple_page_reuse;
    int invalid_page_free;
    int page_fragmentation;
    int pmm_stress;
    int heap_allocation;
    int heap_multiple_allocation;
    int heap_allocation_sizes;
    int heap_free_reuse;
    int heap_coalescing;
    int heap_realloc;
    int heap_stress;
    int heap_out_of_memory;
    int timer_irq;
    int paging_enabled;
    int paging_higher_half;
    int paging_direct_map;
    int paging_null_page;
    int paging_map_unmap;
    int timer_uptime;
    int timer_sleep;
    int thread_create_join;
    int thread_preemption;
    int thread_sleep_order;
    int thread_many;
    int process_create_exit;
    int process_address_spaces;
    int process_threads;
    int process_exit_kills_threads;
    int process_memory_freed;
    int user_entry;
    int user_faults;
    int user_preemption;
    int user_memory_freed;
} kernel_test_results_t;

#endif
