/* No filesystem or standard streams. Telemetry uses uart_send_string directly. */
#include <errno.h>
#include <sys/types.h>
#include <unistd.h>

int _close(int fd) { (void)fd; errno = EBADF; return -1; }
off_t _lseek(int fd, off_t offset, int whence)
{
    (void)fd; (void)offset; (void)whence;
    errno = ESPIPE;
    return (off_t)-1;
}
ssize_t _read(int fd, void *buf, size_t count)
{
    (void)fd; (void)buf; (void)count;
    errno = EBADF;
    return -1;
}
ssize_t _write(int fd, const void *buf, size_t count)
{
    (void)fd; (void)buf; (void)count;
    errno = EBADF;
    return -1;
}
