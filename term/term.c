// The C side of the `term` package: what needs `struct termios`, `ioctl`,
// a signal handler or `poll`. Each function returns plain data and reports
// a failure as an `errno` code, positive from `gf_term_enter` and negative
// from the functions that otherwise return a count.

#define _DEFAULT_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

static struct termios saved;
static bool raw_on = false;
static bool exit_hook = false;
// The SIGWINCH handler writes a byte to this pipe, so that a resize wakes
// `poll` like any input.
static int resize_pipe[2] = {-1, -1};

static void on_winch(int sig) {
  (void)sig;
  int e = errno;
  char c = 0;
  if (resize_pipe[1] >= 0) (void)!write(resize_pipe[1], &c, 1);
  errno = e;
}

void gf_term_leave(void) {
  if (raw_on) tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved);
  raw_on = false;
}

static int nonblocking(int fd) {
  int flags = fcntl(fd, F_GETFL);
  if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) return errno;
  if (fcntl(fd, F_SETFD, FD_CLOEXEC) < 0) return errno;
  return 0;
}

// Puts the terminal in raw mode: no echo, no line editing, no signals from
// keys, and no output processing. Returns 0, or an `errno` code.
int32_t gf_term_enter(void) {
  if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) return ENOTTY;
  if (resize_pipe[0] < 0) {
    if (pipe(resize_pipe) != 0) return errno;
    int err = nonblocking(resize_pipe[0]);
    if (err == 0) err = nonblocking(resize_pipe[1]);
    if (err != 0) return err;
    struct sigaction sa = {0};
    sa.sa_handler = on_winch;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    if (sigaction(SIGWINCH, &sa, NULL) != 0) return errno;
  }
  if (tcgetattr(STDIN_FILENO, &saved) != 0) return errno;
  struct termios raw = saved;
  raw.c_iflag &= ~(tcflag_t)(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
  raw.c_oflag &= ~(tcflag_t)OPOST;
  raw.c_lflag &= ~(tcflag_t)(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
  raw.c_cflag &= ~(tcflag_t)(CSIZE | PARENB);
  raw.c_cflag |= CS8;
  raw.c_cc[VMIN] = 0;
  raw.c_cc[VTIME] = 0;
  if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0) return errno;
  raw_on = true;
  // A normal exit restores the terminal even if the program forgot to.
  // A trap ends the process without exit handlers, so it does not.
  if (!exit_hook) {
    atexit(gf_term_leave);
    exit_hook = true;
  }
  return 0;
}

// The read end of the resize pipe, to wait on with `gf_term_poll`.
int32_t gf_term_resize_fd(void) {
  return resize_pipe[0];
}

// Reads and discards whatever is waiting on a non-blocking descriptor.
void gf_term_drain(int32_t fd) {
  char buf[64];
  while (read(fd, buf, sizeof buf) > 0) {
  }
}

// The terminal's size in columns and rows. Returns 0, or an `errno` code.
int32_t gf_term_size(int32_t *cols, int32_t *rows) {
  struct winsize ws;
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != 0) return errno;
  *cols = ws.ws_col;
  *rows = ws.ws_row;
  return 0;
}

// Waits until one of the `n` descriptors in `fds` can be read or has hung
// up, or until `timeout_ms` passes; -1 waits for ever. Sets `ready[i]` to 1
// for each one that is ready and 0 for the others. Returns how many are
// ready, 0 on a timeout or an interrupting signal, or minus an `errno` code.
int32_t gf_term_poll(const int32_t *fds, int32_t n, uint8_t *ready, int32_t timeout_ms) {
  enum { MAX = 64 };
  if (n < 0 || n > MAX) return -EINVAL;
  struct pollfd p[MAX];
  for (int32_t i = 0; i < n; i++) {
    p[i].fd = fds[i];
    p[i].events = POLLIN;
    p[i].revents = 0;
  }
  int r = poll(p, (nfds_t)n, timeout_ms);
  for (int32_t i = 0; i < n; i++) ready[i] = r > 0 && (p[i].revents & (POLLIN | POLLHUP | POLLERR)) != 0;
  if (r < 0) return errno == EINTR ? 0 : -errno;
  return r;
}

// Reads up to `cap` bytes. Returns the number read, 0 at the end of the
// input, or minus an `errno` code (-EAGAIN when nothing is waiting).
int64_t gf_term_read(int32_t fd, uint8_t *buf, int64_t cap) {
  for (;;) {
    ssize_t r = read(fd, buf, (size_t)cap);
    if (r >= 0) return r;
    if (errno != EINTR) return -errno;
  }
}

// Writes all `n` bytes, waiting while the descriptor is full. Returns 0, or
// an `errno` code.
int32_t gf_term_write(int32_t fd, const uint8_t *buf, int64_t n) {
  while (n > 0) {
    ssize_t r = write(fd, buf, (size_t)n);
    if (r < 0) {
      if (errno == EINTR) continue;
      if (errno == EAGAIN) {
        struct pollfd p = {.fd = fd, .events = POLLOUT};
        poll(&p, 1, -1);
        continue;
      }
      return errno;
    }
    buf += r;
    n -= r;
  }
  return 0;
}
