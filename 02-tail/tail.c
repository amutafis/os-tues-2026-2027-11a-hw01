#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define LINES 10
#define BUF_SIZE 4096

static const char *prog;

/* Извежда "<prog>: <prefix> '<name>'<suffix>: <грешка>" в stderr с fwrite */
static void print_error_ex(const char *prefix, const char *name,
                           const char *suffix, int err) {
  const char *msg = strerror(err);
  fwrite(prog, 1, strlen(prog), stderr);
  fwrite(": ", 1, 2, stderr);
  fwrite(prefix, 1, strlen(prefix), stderr);
  fwrite(" '", 1, 2, stderr);
  fwrite(name, 1, strlen(name), stderr);
  fwrite("'", 1, 1, stderr);
  fwrite(suffix, 1, strlen(suffix), stderr);
  fwrite(": ", 1, 2, stderr);
  fwrite(msg, 1, strlen(msg), stderr);
  fwrite("\n", 1, 1, stderr);
}

static void print_error(const char *prefix, const char *name, int err) {
  print_error_ex(prefix, name, "", err);
}

/* write може да запише по-малко байтове от поисканите - пишем докато свършим */
static int write_all(const char *buf, size_t len) {
  while (len > 0) {
    ssize_t n = write(STDOUT_FILENO, buf, len);
    if (n < 0) {
      if (errno == EINTR) continue;
      print_error("error writing", "standard output", errno);
      return -1;
    }
    buf += n;
    len -= (size_t)n;
  }
  return 0;
}

static int write_str(const char *s) { return write_all(s, strlen(s)); }

/* Намира отместването, от което започват последните LINES реда */
static off_t find_start(int fd, off_t size) {
  char buf[BUF_SIZE];
  off_t pos = size;
  int newlines = 0;

  while (pos > 0) {
    off_t chunk = pos < BUF_SIZE ? pos : BUF_SIZE;
    pos -= chunk;

    if (lseek(fd, pos, SEEK_SET) < 0) return -1;

    ssize_t got = 0;
    while (got < chunk) {
      ssize_t n = read(fd, buf + got, (size_t)(chunk - got));
      if (n < 0) {
        if (errno == EINTR) continue;
        return -1;
      }
      if (n == 0) break;
      got += n;
    }

    /* обхождаме парчето отзад напред */
    for (ssize_t i = got - 1; i >= 0; i--) {
      off_t abs = pos + i;
      if (buf[i] != '\n') continue;
      if (abs == size - 1) continue; /* '\n' в края на файла не започва нов ред */
      newlines++;
      if (newlines == LINES) return abs + 1;
    }
  }
  return 0; /* редовете са по-малко от LINES - извеждаме целия файл */
}

/* Обработва един файл. Връща 0 при успех и -1 при грешка */
static int tail_file(const char *name, int show_header, int *first) {
  int fd = open(name, O_RDONLY);
  if (fd < 0) {
    print_error_ex("cannot open", name, " for reading", errno);
    return -1;
  }

  if (show_header) {
    if (!*first && write_str("\n") < 0) { close(fd); return -1; }
    if (write_str("==> ") < 0 || write_str(name) < 0 || write_str(" <==\n") < 0) {
      close(fd);
      return -1;
    }
  }
  *first = 0;

  /* Пробно четене: при директория read връща EISDIR на всяка файлова система */
  char probe;
  ssize_t p = read(fd, &probe, 1);
  if (p < 0) {
    print_error("error reading", name, errno);
    close(fd);
    return -1;
  }

  off_t size = lseek(fd, 0, SEEK_END);
  if (size < 0) {
    print_error("error reading", name, errno);
    close(fd);
    return -1;
  }

  off_t start = find_start(fd, size);
  if (start < 0 || lseek(fd, start, SEEK_SET) < 0) {
    print_error("error reading", name, errno);
    close(fd);
    return -1;
  }

  /* Копираме от start до края в stdout */
  char buf[BUF_SIZE];
  int status = 0;
  for (;;) {
    ssize_t n = read(fd, buf, sizeof(buf));
    if (n < 0) {
      if (errno == EINTR) continue;
      print_error("error reading", name, errno);
      status = -1;
      break;
    }
    if (n == 0) break;
    if (write_all(buf, (size_t)n) < 0) {
      status = -1;
      break;
    }
  }

  if (close(fd) < 0) {
    print_error("error reading", name, errno);
    status = -1;
  }
  return status;
}

int main(int argc, char const *argv[]) {
  prog = argv[0];
  int show_header = argc > 2;
  int first = 1;
  int exit_code = 0;

  for (int i = 1; i < argc; i++) {
    if (tail_file(argv[i], show_header, &first) < 0) exit_code = 1;
  }
  return exit_code;
}
