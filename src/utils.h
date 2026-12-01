#ifndef UTILS_H
#define UTILS_H

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h> // memset
#include <sys/types.h>

typedef struct s_seeder_opts {
  int threads; // coming soon
  int port;
  const char *seed;
  const char *logfile; // path to a future logfile
} t_seeder_opts;

#endif
