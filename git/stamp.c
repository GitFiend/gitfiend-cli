// The C side of the `git` package: a file's times, which Pithy's `os` does
// not give.

#define _DEFAULT_SOURCE
#include <stdint.h>
#include <sys/stat.h>

// A number that changes when the file at `path` is written to, from when it
// was last changed, its size and its mode, or 0 if there is none. A link is
// not followed.
int64_t pgit_file_stamp(const char *path) {
  struct stat s;
  if (lstat(path, &s) != 0) return 0;
#ifdef __APPLE__
  struct timespec t = s.st_mtimespec;
#else
  struct timespec t = s.st_mtim;
#endif
  uint64_t h = (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
  h = h * 1099511628211u + (uint64_t)s.st_size;
  h = h * 1099511628211u + (uint64_t)s.st_mode;
  return (int64_t)h;
}
