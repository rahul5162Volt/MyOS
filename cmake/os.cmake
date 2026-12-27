# --------------------------------------------------
# OS
# --------------------------------------------------

set(OS_SOURCES
    ${MYOS_ROOT}/os/home/home.c
    ${MYOS_ROOT}/os/home/processes.c
    ${MYOS_ROOT}/os/home/screen_kit.c

    ${MYOS_ROOT}/os/startup/os_startup.c
    ${MYOS_ROOT}/os/startup/os_startup_screen.c
    
    ${MYOS_ROOT}/os/main/os_main.c
    ${MYOS_ROOT}/os/main/os_main_loop.c
    ${MYOS_ROOT}/os/main/os_menu.c
    ${MYOS_ROOT}/os/main/os_menu_screen.c
    ${MYOS_ROOT}/os/main/os_menu_input.c

    ${MYOS_ROOT}/os/applications/application_manager.c
    ${MYOS_ROOT}/os/applications/application_runtime.c
)