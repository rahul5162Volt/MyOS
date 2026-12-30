/*
 * The shell. Reads a line, then runs a built-in command or a program,
 * waiting for it: only one of them reads the keyboard at a time.
 * `sh -c words...` runs one command and exits.
 *
 * There is no working directory yet: a path without a leading "/"
 * starts at the root.
 */

#include <stdint.h>

#include "lib/string.h"
#include "stdio.h"
#include "syscall.h"

#define SH_LINE_MAX 128

#define SH_KEY_BACKSPACE 0x0E
#define SH_KEY_ENTER     0x1C

/* Set by `exit`. */
static int sh_done;

/* Waits for a line, showing it as it is typed. */
static void sh_read_line(char* line)
{
    uint32_t length = 0;

    for (;;)
    {
        uint32_t event = sys_read_key();
        uint32_t code = KEY_EVENT_CODE(event);
        char character = (char)KEY_EVENT_ASCII(event);

        if (KEY_EVENT_FLAGS(event) & KEY_RELEASED)
        {
            continue;
        }

        if (code == SH_KEY_ENTER)
        {
            break;
        }

        if (code == SH_KEY_BACKSPACE && length != 0)
        {
            --length;
            putchar('\b');
        }
        else if (character != '\0' && !(KEY_EVENT_FLAGS(event) & (KEY_CTRL | KEY_ALT)) &&
                 length < SH_LINE_MAX - 1)
        {
            line[length++] = character;
            putchar(character);
        }
    }

    line[length] = '\0';
    putchar('\n');
}

/*
 * Cuts the line into words at spaces; "double quotes" keep spaces in a
 * word. Returns how many, with words[count] set to 0.
 */
static int sh_split(char* line, char** words)
{
    int count = 0;
    char* from = line;

    while (count < PROGRAM_ARGUMENTS_MAX)
    {
        while (*from == ' ')
        {
            ++from;
        }

        if (*from == '\0')
        {
            break;
        }

        char* to = from;
        int quoted = 0;

        words[count++] = to;

        for (; *from != '\0' && (quoted || *from != ' '); ++from)
        {
            if (*from == '"')
            {
                quoted = !quoted;
            }
            else
            {
                *to++ = *from;
            }
        }

        if (*from != '\0')
        {
            ++from;
        }

        *to = '\0';
    }

    words[count] = 0;

    return count;
}

static const char* sh_error_text(int error)
{
    switch (error)
    {
        case VFS_ERROR_NOT_FOUND:
            return "not found";
        case VFS_ERROR_IS_DIRECTORY:
            return "is a directory";
        case VFS_ERROR_BAD_PATH:
            return "bad path";
        case VFS_ERROR_IO:
            return "disk error";
        case VFS_ERROR_EXISTS:
            return "already exists";
        case VFS_ERROR_NOT_WRITABLE:
            return "not allowed";
        case VFS_ERROR_NO_SPACE:
            return "disk full";
        case VFS_ERROR_BUSY:
            return "file is open";
        case VFS_ERROR_NO_MEMORY:
        case PROGRAM_ERROR_NO_MEMORY:
            return "out of memory";
        case PROGRAM_ERROR_NOT_PROGRAM:
            return "not a program";
        case PROGRAM_ERROR_64BIT:
            return "a 64-bit program; this 32-bit system can't run it";
        case PROGRAM_ERROR_ARGUMENTS:
            return "arguments too long";
        default:
            return "failed";
    }
}

/* The absolute form of `name`. A path too long is left for the kernel to refuse. */
static void sh_path(char* path, const char* name)
{
    snprintf(path, VFS_PATH_MAX + 1, "%s%s", name[0] == '/' ? "" : "/", name);
}

static void sh_help(void)
{
    puts("help             this list");
    puts("ls [path]        list a directory");
    puts("cat file...      show files");
    puts("mkdir folder...  make folders");
    puts("mv from to       rename, or move a file into a folder");
    puts("echo [words]     print the words");
    puts("ps               list processes");
    puts("mem              memory in use");
    puts("clear            empty the screen");
    puts("edit <file>      the text editor");
    puts("reboot           restart the computer");
    puts("exit             leave the shell");
    puts("Anything else runs a program: a path, or a name in /bin.");
}

static void sh_echo(int count, char** words)
{
    for (int i = 1; i < count; ++i)
    {
        printf("%s%s", i > 1 ? " " : "", words[i]);
    }

    putchar('\n');
}

static void sh_list(const char* name)
{
    char path[VFS_PATH_MAX + 1];
    vfs_stat_t stat;
    vfs_dir_entry_t entry;

    sh_path(path, name);

    int error = sys_stat(path, &stat);

    if (error == 0 && stat.type != VFS_TYPE_DIRECTORY)
    {
        printf("%10u  %s\n", (unsigned)stat.size, name);
        return;
    }

    int handle = error == 0 ? sys_open(path) : error;

    if (handle < 0)
    {
        printf("ls: %s: %s\n", name, sh_error_text(handle));
        return;
    }

    while (sys_read_dir(handle, &entry) == 1)
    {
        if (entry.type == VFS_TYPE_DIRECTORY)
        {
            printf("     <dir>  %s\n", entry.name);
        }
        else
        {
            printf("%10u  %s\n", (unsigned)entry.size, entry.name);
        }
    }

    sys_close(handle);
}

static void sh_cat(const char* name)
{
    char path[VFS_PATH_MAX + 1];
    char data[SYSCALL_WRITE_MAX];
    char last = '\n';
    int32_t count = 0;

    sh_path(path, name);

    int handle = sys_open(path);

    while (handle >= 0 && (count = sys_read(handle, data, sizeof(data))) > 0)
    {
        uint32_t kept = 0;

        /* Windows line ends would show as "?", and so would tabs. */
        for (int32_t i = 0; i < count; ++i)
        {
            if (data[i] != '\r')
            {
                data[kept++] = data[i] == '\t' ? ' ' : data[i];
            }
        }

        if (kept != 0)
        {
            sys_write(data, kept);
            last = data[kept - 1];
        }
    }

    if (last != '\n')
    {
        putchar('\n');
    }

    if (handle < 0 || count < 0)
    {
        printf("cat: %s: %s\n", name, sh_error_text(handle < 0 ? handle : count));
    }

    if (handle >= 0)
    {
        sys_close(handle);
    }
}

static void sh_make_folder(const char* name)
{
    char path[VFS_PATH_MAX + 1];

    sh_path(path, name);

    /* "mkdir docs/" means "docs". */
    for (size_t length = strlen(path); length > 1 && path[length - 1] == '/'; --length)
    {
        path[length - 1] = '\0';
    }

    int error = sys_mkdir(path);

    if (error != 0)
    {
        printf("mkdir: %s: %s\n", name, sh_error_text(error));
    }
}

/* Whether two paths name one thing: the disk ignores case. */
static int sh_same_path(const char* a, const char* b)
{
    for (; *a != '\0' || *b != '\0'; ++a, ++b)
    {
        char x = *a >= 'A' && *a <= 'Z' ? (char)(*a - 'A' + 'a') : *a;
        char y = *b >= 'A' && *b <= 'Z' ? (char)(*b - 'A' + 'a') : *b;

        if (x != y)
        {
            return 0;
        }
    }

    return 1;
}

/* A folder as the target means "into it, under the same name". */
static void sh_move(const char* name, const char* target)
{
    char from[VFS_PATH_MAX + 1];
    char to[VFS_PATH_MAX + 1];
    vfs_stat_t stat;

    sh_path(from, name);
    sh_path(to, target);

    if (!sh_same_path(from, to) && sys_stat(to, &stat) == 0 && stat.type == VFS_TYPE_DIRECTORY)
    {
        const char* base = from;
        size_t length = strlen(to);

        for (const char* at = from; *at != '\0'; ++at)
        {
            base = *at == '/' ? at + 1 : base;
        }

        snprintf(to + length, sizeof(to) - length, "%s%s", to[length - 1] == '/' ? "" : "/", base);
    }

    int error = sys_rename(from, to);

    if (error != 0)
    {
        printf("mv: %s: %s\n", name, sh_error_text(error));
    }
}

static void sh_processes(void)
{
    process_info_t info;

    puts("  PID  THREADS  NAME");

    for (uint32_t i = 0; sys_process_info(i, &info) == 1; ++i)
    {
        printf("%5u  %7u  %s\n", (unsigned)info.pid, (unsigned)info.threads, info.name);
    }
}

static void sh_memory(void)
{
    memory_info_t info;

    sys_memory_info(&info);
    printf("%u KB total, %u KB used, %u KB free\n", (unsigned)info.total_kb,
           (unsigned)(info.total_kb - info.free_kb), (unsigned)info.free_kb);
}

/* Runs words[0]: a path as it stands, a plain name from /bin, ".elf" optional. */
static void sh_program(char** words)
{
    static const char* const forms[] = {"/bin/%s", "/bin/%s.elf"};
    char path[VFS_PATH_MAX + 1];
    int code = 0;
    int error = VFS_ERROR_NOT_FOUND;

    if (strchr(words[0], '/') != 0)
    {
        sh_path(path, words[0]);
        error = sys_run(path, words, &code);
    }
    else
    {
        for (uint32_t i = 0; i < 2 && error == VFS_ERROR_NOT_FOUND; ++i)
        {
            snprintf(path, sizeof(path), forms[i], words[0]);
            error = sys_run(path, words, &code);
        }
    }

    if (error != 0)
    {
        printf("%s: %s\n", words[0], sh_error_text(error));
    }
    else if (PROCESS_FAULTED(code))
    {
        printf("%s: crashed (CPU exception %d)\n", words[0], -256 - code);
    }
}

static void sh_command(int count, char** words)
{
    const char* command = words[0];

    if (strcmp(command, "help") == 0)
    {
        sh_help();
    }
    else if (strcmp(command, "echo") == 0)
    {
        sh_echo(count, words);
    }
    else if (strcmp(command, "ls") == 0)
    {
        sh_list(count > 1 ? words[1] : "/");
    }
    else if (strcmp(command, "cat") == 0)
    {
        if (count == 1)
        {
            puts("usage: cat file...");
        }

        for (int i = 1; i < count; ++i)
        {
            sh_cat(words[i]);
        }
    }
    else if (strcmp(command, "mkdir") == 0)
    {
        if (count == 1)
        {
            puts("usage: mkdir folder...");
        }

        for (int i = 1; i < count; ++i)
        {
            sh_make_folder(words[i]);
        }
    }
    else if (strcmp(command, "mv") == 0)
    {
        if (count == 3)
        {
            sh_move(words[1], words[2]);
        }
        else
        {
            puts("usage: mv from to");
        }
    }
    else if (strcmp(command, "ps") == 0)
    {
        sh_processes();
    }
    else if (strcmp(command, "mem") == 0)
    {
        sh_memory();
    }
    else if (strcmp(command, "clear") == 0)
    {
        sys_clear();
    }
    else if (strcmp(command, "reboot") == 0)
    {
        sys_reboot();
    }
    else if (strcmp(command, "exit") == 0)
    {
        sh_done = 1;
    }
    else
    {
        sh_program(words);
    }
}

int main(int argc, char** argv)
{
    char line[SH_LINE_MAX];
    char* words[PROGRAM_ARGUMENTS_MAX + 1];

    if (argc > 2 && strcmp(argv[1], "-c") == 0)
    {
        sh_command(argc - 2, argv + 2);
        return 0;
    }

    puts("MyOS shell. Type help for the commands.");

    while (!sh_done)
    {
        printf("myos> ");
        sh_read_line(line);

        int count = sh_split(line, words);

        if (count != 0)
        {
            sh_command(count, words);
        }
    }

    return 0;
}
