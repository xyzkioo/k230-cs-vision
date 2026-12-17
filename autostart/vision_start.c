/* RT-Smart fast-boot entry for the K230 chess vision pipeline. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

static void trim_eol(char *line)
{
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' ||
                       line[len - 1] == ' ' || line[len - 1] == '\t')) {
        line[--len] = '\0';
    }
}

static void load_target(char *exec_buf, size_t exec_sz, char *cfg_buf, size_t cfg_sz)
{
    snprintf(exec_buf, exec_sz, "/sdcard/vb-all.elf");
    snprintf(cfg_buf, cfg_sz, "/sdcard/preview-full.cfg");

    FILE *fp = fopen("/sdcard/autostart.conf", "r");
    if (!fp)
        return;

    char line[256];
    int field = 0;
    while (field < 2 && fgets(line, sizeof(line), fp)) {
        trim_eol(line);
        if (line[0] == '\0' || line[0] == '#')
            continue;
        if (field == 0)
            snprintf(exec_buf, exec_sz, "%s", line);
        else
            snprintf(cfg_buf, cfg_sz, "%s", line);
        field++;
    }
    fclose(fp);
}

static void log_status(const char *msg)
{
    FILE *status = fopen("/sdcard/vision-autostart.log", "a");
    if (status) {
        fputs(msg, status);
        fclose(status);
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    const char *origin = (argv && argv[0] && strcmp(argv[0], "@preload") == 0)
        ? "preload" : "manual";

    const struct timespec interval = {.tv_nsec = 100000000};
    static const char isp[] = "/bin/gc2093-1280x720_auto.json";

    /* Wait briefly for SD card mount if booting early. */
    for (int attempt = 0; attempt < 30; ++attempt) {
        if (access("/sdcard", R_OK) == 0 && access(isp, R_OK) == 0)
            break;
        nanosleep(&interval, NULL);
    }

    if (access("/sdcard/no-autostart", F_OK) == 0) {
        char msg[128];
        snprintf(msg, sizeof(msg), "%s skipped (/sdcard/no-autostart present)\n", origin);
        log_status(msg);
        fputs(msg, stdout);
        return 0;
    }

    char executable[256];
    char config[256];
    load_target(executable, sizeof(executable), config, sizeof(config));

    int ready = 0;
    for (int attempt = 0; attempt < 80; ++attempt) {
        if (access(executable, R_OK) == 0 && access(config, R_OK) == 0 &&
            access(isp, R_OK) == 0) {
            ready = 1;
            break;
        }
        nanosleep(&interval, NULL);
    }

    if (!ready) {
        char msg[600];
        snprintf(msg, sizeof(msg), "%s failed: missing %s, %s, or %s\n",
                 origin, executable, config, isp);
        log_status(msg);
        fputs(msg, stderr);
        return 1;
    }

    char msg[600];
    snprintf(msg, sizeof(msg), "%s exec %s %s\n", origin, executable, config);
    log_status(msg);
    printf("[Autostart] %s", msg);
    fflush(stdout);

    pid_t pid = fork();
    if (pid > 0) {
        /* Parent exits immediately so console/MSH stays responsive. */
        return 0;
    }

    if (pid == 0) {
        (void)setsid();
    }

    int devnull = open("/dev/null", O_RDONLY);
    if (devnull >= 0) {
        (void)dup2(devnull, STDIN_FILENO);
        if (devnull > STDERR_FILENO)
            close(devnull);
    }

    int logfd = open("/sdcard/vision-live.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (logfd >= 0) {
        (void)dup2(logfd, STDOUT_FILENO);
        (void)dup2(logfd, STDERR_FILENO);
        if (logfd > STDERR_FILENO)
            close(logfd);
    }

    char *const command[] = {executable, config, NULL};
    execv(executable, command);
    perror("[Autostart] execv");
    _exit(127);
}
