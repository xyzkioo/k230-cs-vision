/* Stream a verified K230 OTA v1 kdimage sequentially into /dev/ota. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <kdimg_path>\n", argv[0]);
        return 2;
    }

    int in_fd = open(argv[1], O_RDONLY);
    if (in_fd < 0) {
        perror("open kdimg");
        return 1;
    }

    struct stat st;
    if (fstat(in_fd, &st) != 0 || st.st_size <= 0) {
        perror("fstat kdimg");
        close(in_fd);
        return 1;
    }

    int ota_fd = open("/dev/ota", O_WRONLY);
    if (ota_fd < 0) {
        perror("open /dev/ota");
        close(in_fd);
        return 1;
    }

    unsigned char buf[4096];
    unsigned long long total = 0;
    const unsigned long long expected = (unsigned long long)st.st_size;

    for (;;) {
        ssize_t got = read(in_fd, buf, sizeof(buf));
        if (got == 0)
            break;
        if (got < 0) {
            if (errno == EINTR)
                continue;
            perror("read kdimg");
            close(ota_fd);
            close(in_fd);
            return 1;
        }

        ssize_t written = 0;
        while (written < got) {
            ssize_t w = write(ota_fd, buf + written, (size_t)(got - written));
            if (w <= 0) {
                if (w < 0 && errno == EINTR)
                    continue;
                fprintf(stderr, "[OTA] write failed at offset %llu (ret=%zd errno=%d)\n",
                        total + (unsigned long long)written, w, errno);
                close(ota_fd);
                close(in_fd);
                return 1;
            }
            written += w;
        }
        total += (unsigned long long)got;
        if ((total % (256u * 1024u)) == 0 || total == expected) {
            printf("[OTA] streamed %llu / %llu bytes\n", total, expected);
            fflush(stdout);
        }
    }

    close(ota_fd);
    close(in_fd);

    if (total != expected) {
        fprintf(stderr, "[OTA] size mismatch: wrote %llu, expected %llu\n", total, expected);
        return 1;
    }
    printf("[OTA] SUCCESS: wrote and verified %llu bytes via /dev/ota\n", total);
    return 0;
}
